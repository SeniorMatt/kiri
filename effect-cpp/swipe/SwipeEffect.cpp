/*
    Kiri touchpad swipe. License: GPL-3.0-or-later.
*/
#include "SwipeEffect.h"

#include "input.h"
#include "input_event.h"
#include "../common/NiriSwipe.h"
#include "../common/TouchpadConfig.h"
#include "../common/PointerGrab.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>

#include "KiriDBus.h"
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QUuid>

#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(KIRI_SWIPE, "kiri.swipe", QtWarningMsg)

namespace KWin
{

// niri: "Threshold copied from GNOME Shell."
static constexpr double AxisLockDistance = 16.0;
// kiri_decorations paints a parked full-screen X11 window (see its setParkedPositions) somewhere else than its real
// place and
// publishes the offset as window data; the swipe moves the window from where it is painted
static constexpr int ParkedOffsetRole = 0x4B495250;
static double paintedX(const EffectWindow *w)
{
    const QVariant offset = w->data(ParkedOffsetRole);
    return w->frameGeometry().x() + (offset.isValid() ? offset.toPointF().x() : 0.0);
}
// the release has to arrive from the script within this, or the picture is dropped
static constexpr double HeldTimeout = 0.5;
// a swipe is painted from the lock with what the last begin said; when the script's own begin has not come within this,
// the script does not take the swipe (it is not running, or does not scroll this desktop) and the windows go back
static constexpr double BridgeTimeout = 0.4;
// how long a window takes to glide from where it was painted to where it belongs when that changes at once (the
// script's begin arrives with other windows or another scale, or the swipe is given up)
static constexpr double CatchUpTime = 0.2;

static QString plainId(const QString &id)
{
    QString s = id;
    s.remove(QLatin1Char('{')).remove(QLatin1Char('}'));
    return s.toLower();
}

// the middle button of a drag does not reach the windows or KWin's own window actions (Meta+middle raises and lowers)
class SwipeEffect::PointerFilter : public InputEventFilter
{
public:
    explicit PointerFilter(SwipeEffect *effect)
        : InputEventFilter(InputFilterOrder::Effects)
        , m_effect(effect)
    {
    }
    bool pointerButton(PointerButtonEvent *event) override
    {
        return m_effect->consumesPointerButton(event);
    }

private:
    SwipeEffect *m_effect;
};

// While the overview is open its 3-finger swipes belong to it (it follows the fingers itself): KWin's own handlers (the
// script's poll, the desktop switch) must not see them. This filter sits before the global shortcuts, which recognize them.
class SwipeEffect::SwipeFilter : public InputEventFilter
{
public:
    explicit SwipeFilter(SwipeEffect *effect)
        : InputEventFilter(InputFilterOrder::TabBox)
        , m_effect(effect)
    {
    }
    bool swipeGestureBegin(PointerSwipeGestureBeginEvent *) override { return m_effect->m_overviewSwipe; }
    bool swipeGestureUpdate(PointerSwipeGestureUpdateEvent *) override { return m_effect->m_overviewSwipe; }
    bool swipeGestureEnd(PointerSwipeGestureEndEvent *) override { return m_effect->m_overviewSwipe; }
    bool swipeGestureCancelled(PointerSwipeGestureCancelEvent *) override { return m_effect->m_overviewSwipe; }

private:
    SwipeEffect *m_effect;
};

SwipeEffect::SwipeEffect()
{
    m_swipeFilter = std::make_unique<SwipeFilter>(this);
    input()->installInputEventFilter(m_swipeFilter.get());
    KiriDBus::registerObject(QStringLiteral("/KiriSwipe"), this);
    m_animWatch = NiriAnim::watch(this);
    input()->installInputEventSpy(this);
    m_filter = std::make_unique<PointerFilter>(this);
    input()->installInputEventFilter(m_filter.get());
    // m_g0 is keyed by window pointer and lockVisual() calls scrolls() on its keys: a deleted window must go
    // a closed window is still painted (its close animation) where the swipe had put it: it stays in m_g0 as long as it
    // lives, and is dropped when it is gone (pruneGhosts)
    connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *w) {
        m_catch.remove(w);
        m_glide.remove(w);
        m_seen.remove(w);
        if (m_g0.contains(w) && m_visual != Visual::Off) {
            m_ghosts.insert(w, QPointer<EffectWindow>(w));
        } else {
            m_g0.remove(w);
        }
    });
}

void SwipeEffect::pruneGhosts()
{
    for (auto it = m_ghosts.begin(); it != m_ghosts.end();) {
        if (it.value().isNull()) {
            m_g0.remove(it.key());
            m_catch.remove(it.key());
            m_glide.remove(it.key());
            m_seen.remove(it.key());
            it = m_ghosts.erase(it);
        } else {
            ++it;
        }
    }
}

// a cubic Hermite from where the window is painted, at the speed it moves, to where the layout wants it at rest: a new
// target while it still glides carries the speed on (no hitch), like niri's springs
double SwipeEffect::glideValue(EffectWindow *w) const
{
    const auto it = m_glide.constFind(w);
    if (it == m_glide.constEnd()) {
        return 0.0;
    }
    const double p = it->since < 0.0 ? 0.0 : std::clamp((m_frameTime - it->since) / CatchUpTime, 0.0, 1.0);
    const double h00 = 2 * p * p * p - 3 * p * p + 1, h10 = p * p * p - 2 * p * p + p, h01 = -2 * p * p * p + 3 * p * p;
    return h00 * it->from + h10 * CatchUpTime * it->v0 + h01 * it->to;
}

double SwipeEffect::glideVelocity(EffectWindow *w) const
{
    const auto it = m_glide.constFind(w);
    if (it == m_glide.constEnd() || it->since < 0.0) {
        return 0.0;
    }
    const double p = std::clamp((m_frameTime - it->since) / CatchUpTime, 0.0, 1.0);
    const double d00 = 6 * p * p - 6 * p, d10 = 3 * p * p - 4 * p + 1, d01 = -6 * p * p + 6 * p;
    return (d00 * it->from + d10 * CatchUpTime * it->v0 + d01 * it->to) / CatchUpTime;
}

bool SwipeEffect::glidesActive() const
{
    for (auto it = m_glide.cbegin(); it != m_glide.cend(); ++it) {
        if (it->since < 0.0 || m_frameTime - it->since < CatchUpTime) {
            return true;
        }
    }
    return false;
}

// While the view settles the script does not move the windows any more: they only move when the layout changes (a window
// closed or opened, a column moved). Where the settle ends for a window is where it was at the release (g0) plus the
// settle's travel; where the layout now wants it is its frame. The difference is eased in, from where it is painted now.
void SwipeEffect::checkRelayout()
{
    if (m_visual != Visual::Settle || !m_began) {
        return;
    }
    const double finalShift = m_sEnd - (m_springTo - m_springFrom);
    for (auto it = m_seen.begin(); it != m_seen.end(); ++it) {
        EffectWindow *w = it.key();
        const double x = w->frameGeometry().x();
        if (std::abs(x - it.value()) < 0.01) {
            continue;
        }
        it.value() = x;
        if (!m_g0.contains(w) || m_ghosts.contains(w) || !scrolls(w)) {
            continue;
        }
        const double wanted = x - (m_g0.value(w) + finalShift);
        const double now = glideValue(w);
        const double speed = glideVelocity(w);
        if (std::abs(wanted - now) < 0.5 && !m_glide.contains(w)) {
            continue; // the script's own move to where the settle ends
        }
        Glide g;
        g.from = now;
        g.v0 = speed;
        g.to = wanted;
        g.since = m_frameTime;
        m_glide.insert(w, g);
    }
}

SwipeEffect::~SwipeEffect()
{
    if (m_visual != Visual::Off) {
        effects->setProperty("kiriSwipeVisual", false);
        effects->setProperty("kiriSwipeSettling", false);
        effects->addRepaintFull();
    }
    input()->uninstallInputEventSpy(this);
    input()->uninstallInputEventFilter(m_filter.get());
    input()->uninstallInputEventFilter(m_swipeFilter.get());
    KiriDBus::unregisterObject(QStringLiteral("/KiriSwipe"), this);
}

void SwipeEffect::reconfigure(ReconfigureFlags)
{
    NiriAnim::load(); // niri's `animations` block
}

bool SwipeEffect::supported()
{
    return true;
}

void SwipeEffect::swipeGestureBegin(PointerSwipeGestureBeginEvent *event)
{
    stashPrevious();
    m_queue.clear();
    m_ended = false;
    m_pointerSwipe = false;
    m_cumulative = QPointF();
    m_overviewSent = false;
    // 3 fingers in the open overview: the overview takes the swipe (this is read again when it ends)
    m_overviewSwipe = event->fingerCount == 3 && effects->property("kiriOverviewOpen").toBool() && NiriAnim::config().gestureScroll;
    const TouchpadConfig config = TouchpadConfig::read();
    m_natural = config.natural;
    // a gesture that is switched off in the settings is left alone (the script registers no handler for it either)
    const NiriAnim::Config &gestures = NiriAnim::config();
    const bool wanted = (event->fingerCount == 3 && gestures.gestureScroll) || (event->fingerCount == 4 && gestures.gestureOverview);
    if (wanted) {
        m_fingers = event->fingerCount;
        m_phase = Phase::Pending;
        m_id++;
    } else {
        m_phase = Phase::Idle;
    }
}

void SwipeEffect::swipeGestureUpdate(PointerSwipeGestureUpdateEvent *event)
{
    // niri reads dx_unaccelerated(). KWin passes exactly that on since Plasma 6.2 (backends/libinput GestureEvent::delta
    // uses libinput_event_gesture_get_dx_unaccelerated, "don't apply pointer acceleration to touchpad gestures"), and this
    // effect needs KWin 6.7.90 or newer: the delta is niri's own, whatever the pointer speed and profile are. Undoing an
    // acceleration that was never applied made the view run at 0.4x to 4x the speed of niri's depending on the speed
    // setting.
    const double ux = event->delta.x();
    const double uy = event->delta.y();
    if (m_phase == Phase::Pending) {
        m_cumulative += QPointF(ux, uy);
        if (m_cumulative.x() * m_cumulative.x() + m_cumulative.y() * m_cumulative.y() >= AxisLockDistance * AxisLockDistance) {
            m_phase = std::abs(m_cumulative.x()) > std::abs(m_cumulative.y()) ? Phase::Horizontal : Phase::Vertical;
            if (m_phase == Phase::Horizontal && m_fingers == 3 && !m_overviewSwipe) {
                lockVisual();
            }
            // like niri, the travel before the lock is dropped; the view starts with this event's delta
        }
    }
    if (m_overviewSwipe) {
        // the overview paints the view and the desktops where the fingers put them, in this very event
        if (m_phase == Phase::Horizontal) {
            effects->setProperty("kiriOverviewSwipe", QVariantList{++m_overviewSeq, 3, 0.0, m_natural ? -ux : ux});
        } else if (m_phase == Phase::Vertical) {
            effects->setProperty("kiriOverviewSwipe", QVariantList{++m_overviewSeq, 4, 0.0, m_natural ? -uy : uy});
        }
        return;
    }
    // 3 fingers: the horizontal travel scrolls the view; 4 fingers: the vertical travel opens the overview
    if (m_phase == Phase::Horizontal && m_fingers == 3) {
        const double dx = m_natural ? -ux : ux; // niri inverts the delta with natural scrolling
        m_queue.append({event->time.count() / 1000.0, dx});
        m_pos += dx;
        qCDebug(KIRI_SWIPE) << "in" << std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() << "pos" << m_pos << "shift" << shift();
        if (m_visual == Visual::Drag) {
            effects->addRepaintFull();
        }
    } else if (m_phase == Phase::Vertical && m_fingers == 4) {
        // niri's overview gesture uses the delta as the touchpad reports it (uninverted_delta_y), not the natural-
        // scrolling one
        m_queue.append({event->time.count() / 1000.0, uy});
        // the overview effect follows the fingers on its own, in this very event: the script's poll and its call back take two
        // frames. It gets the same travel as the script (the script still decides how the gesture ends).
        if (!m_overviewSent) {
            m_overviewSent = true;
            effects->setProperty("kiriOverviewSwipe", QVariantList{++m_overviewSeq, 0, 0.0, 0.0});
        }
        effects->setProperty("kiriOverviewSwipe", QVariantList{++m_overviewSeq, 1, event->time.count() / 1000.0, uy});
    }
}

// niri's SpatialMovementGrab for the view: Mod+middle button, then the pointer's travel. Below 8 px nothing happens (the
// press is not a click either); then a horizontal drag scrolls the view 1:1 with the pointer (the view moves the other
// way, as the content follows the pointer), a vertical one is the workspace switch (kiri_desktop_switch).
void SwipeEffect::pointerButton(PointerButtonEvent *event)
{
    if (event->button != Qt::MiddleButton) {
        return;
    }
    if (event->state == PointerButtonState::Pressed) {
        if (m_pointer || !PointerGrab::mayStart(event->modifiers)) {
            return;
        }
        stashPrevious();
        m_queue.clear();
        m_ended = false;
        m_cumulative = QPointF();
        m_natural = false;
        m_fingers = 3;
        m_pointer = true;
        m_pointerSwipe = true;
        m_consume = true;
        m_phase = Phase::Pending;
        m_id++;
    } else if (m_pointer) {
        // niri ends the grab when the middle button is released, whatever other buttons are still held (waiting for all of
        // them left the drag running with no button down)
        m_pointer = false;
        if (m_phase == Phase::Horizontal) {
            finish(event->timestamp);
        } else if (m_phase == Phase::Pending) {
            m_phase = Phase::Idle;
            performClick(); // never got to 8 px: the click that the grab took from Plasma's window actions
        } else {
            m_phase = Phase::Idle; // never got to 8 px, or went vertical (the workspace switch is kiri_desktop_switch's)
        }
    }
}

// Plasma's Mod+middle click ([MouseBindings] CommandAll2) for the window under the pointer, as far as an effect can: the
// window menu (the "Window Operations Menu" shortcut acts on the active window, so it is activated first), the activating
// commands and Minimize. Raising and lowering have no effect API; the rest does nothing, as before.
void SwipeEffect::performClick()
{
    const QString command = PointerGrab::clickCommand();
    const QPointF pos = effects->cursorPos();
    EffectWindow *target = nullptr;
    const auto stack = effects->stackingOrder();
    for (auto it = stack.crbegin(); it != stack.crend(); ++it) {
        EffectWindow *w = *it;
        if (w->isOnCurrentDesktop() && w->isOnCurrentActivity() && !w->isMinimized() && w->isVisible() && !w->isDeleted() && w->isNormalWindow() && w->frameGeometry().contains(pos)) {
            target = w;
            break;
        }
    }
    if (!target) {
        return;
    }
    if (command == QLatin1String("operations menu")) {
        effects->activateWindow(target);
        QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/component/kwin"),
                                                              QStringLiteral("org.kde.kglobalaccel.Component"), QStringLiteral("invokeShortcut"));
        message << QStringLiteral("Window Operations Menu");
        QDBusConnection::sessionBus().asyncCall(message);
    } else if (command.startsWith(QLatin1String("activate"))) {
        effects->activateWindow(target);
    } else if (command == QLatin1String("minimize")) {
        target->minimize();
    }
}

void SwipeEffect::pointerMotion(PointerMotionEvent *event)
{
    if (!m_pointer) {
        return;
    }
    const QPointF delta = event->delta;
    if (m_phase == Phase::Pending) {
        m_cumulative += delta;
        if (m_cumulative.x() * m_cumulative.x() + m_cumulative.y() * m_cumulative.y() >= PointerGrab::AxisLockDistance * PointerGrab::AxisLockDistance) {
            m_phase = std::abs(m_cumulative.x()) > std::abs(m_cumulative.y()) ? Phase::Horizontal : Phase::Vertical;
            if (m_phase == Phase::Horizontal) {
                lockVisual();
                // the script is not polling for a pointer: wake it (it starts the poll timer)
                QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/component/kiri"),
                                                                      QStringLiteral("org.kde.kglobalaccel.Component"), QStringLiteral("invokeShortcut"));
                message << QStringLiteral("view-scroll-pointer");
                QDBusConnection::sessionBus().asyncCall(message);
            }
            // niri sends the whole travel since the press to the gesture (-c.x), not just this event's delta
            if (m_phase == Phase::Horizontal) {
                const double dx = -m_cumulative.x();
                m_queue.append({event->timestamp.count() / 1000.0, dx});
                m_pos += dx;
            }
            return;
        }
        return;
    }
    if (m_phase == Phase::Horizontal) {
        const double dx = -delta.x();
        m_queue.append({event->timestamp.count() / 1000.0, dx});
        m_pos += dx;
        if (m_visual == Visual::Drag) {
            effects->addRepaintFull();
        }
    }
}

bool SwipeEffect::consumesPointerButton(PointerButtonEvent *event)
{
    if (event->button != Qt::MiddleButton || !m_consume) {
        return false;
    }
    if (event->state == PointerButtonState::Released) {
        m_consume = false;
    }
    return true;
}

void SwipeEffect::finish(std::chrono::microseconds time)
{
    if (m_phase == Phase::Idle) {
        return;
    }
    if (m_overviewSwipe) {
        m_overviewSwipe = false;
        m_phase = Phase::Idle;
        effects->setProperty("kiriOverviewSwipe", QVariantList{++m_overviewSeq, 5, 0.0, 0.0});
        return;
    }
    qCDebug(KIRI_SWIPE) << "end" << std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    // niri ends the view gesture on cancel as well
    m_queue.append({time.count() / 1000.0, 0.0});
    m_ended = true;
    if (m_overviewSent) {
        m_overviewSent = false;
        effects->setProperty("kiriOverviewSwipe", QVariantList{++m_overviewSeq, 2, 0.0, 0.0});
    }
    if (m_visual == Visual::Drag) {
        // the picture waits where the fingers left it for the script to say how the view settles
        m_sEnd = shift();
        m_visual = Visual::Held;
        m_since = nowSeconds();
        effects->addRepaintFull();
    }
}

void SwipeEffect::swipeGestureEnd(PointerSwipeGestureEndEvent *event)
{
    finish(event->time);
}

void SwipeEffect::swipeGestureCancelled(PointerSwipeGestureCancelEvent *event)
{
    finish(event->time);
}

// what poll() reports for the swipe that is running now; forceEnd: it is over (a new one starts on top of it)
QString SwipeEffect::snapshot(bool forceEnd) const
{
    static const char phases[] = {'i', 'p', 'h', 'v'};
    QString out = QStringLiteral("{\"id\":%1,\"f\":%4,\"phase\":\"%2\",\"end\":%3,\"d0\":%5,\"ptr\":%6,\"ev\":[")
                      .arg(m_id)
                      .arg(QLatin1Char(phases[static_cast<int>(m_phase)]))
                      .arg(m_ended || forceEnd ? QStringLiteral("true") : QStringLiteral("false"))
                      .arg(m_fingers)
                      .arg(m_d0, 0, 'f', 3)
                      .arg(m_pointerSwipe ? QStringLiteral("true") : QStringLiteral("false"));
    for (int i = 0; i < m_queue.size(); i++) {
        out += QStringLiteral("%1[%2,%3]").arg(i ? QStringLiteral(",") : QString()).arg(m_queue[i].ms, 0, 'f', 3).arg(m_queue[i].dx, 0, 'f', 4);
    }
    out += QStringLiteral("]}");
    return out;
}

// a swipe that begins before the script has polled the end of the one before would drop that end: the old swipe is
// kept as it is, marked ended, and poll() hands it over first, so the script always sees every swipe through to its end
void SwipeEffect::stashPrevious()
{
    if (m_phase != Phase::Idle) {
        if (m_backlog.size() >= 8) {
            m_backlog.removeFirst();
        }
        m_backlog.append(snapshot(true));
    }
}

QString SwipeEffect::poll()
{
    if (!m_backlog.isEmpty()) {
        return m_backlog.takeFirst();
    }
    const QString out = snapshot(false);
    m_queue.clear();
    if (m_ended) {
        m_phase = Phase::Idle;
        m_ended = false;
    }
    return out;
}

double SwipeEffect::nowSeconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool SwipeEffect::isActive() const
{
    return m_visual != Visual::Off;
}

int SwipeEffect::requestedEffectChainPosition() const
{
    return 97; // before kiri_motion (98) and kiri_decorations (99), which then see the shifted windows
}

// the swipe locked horizontally: remember where the windows are, and where the picture is if it still settles
void SwipeEffect::lockVisual()
{
    m_d0 = 0.0;
    double s0 = 0.0;
    pruneGhosts();
    // where every window is painted now, relative to its frame (a picture still held or settling)
    QHash<EffectWindow *, double> painted;
    if (m_visual != Visual::Off && m_visual != Visual::Fade && m_began) {
        bool found = false;
        for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
            const double offset = windowOffset(it.key());
            painted.insert(it.key(), offset);
            if (!found && scrolls(it.key()) && !m_ghosts.contains(it.key())) {
                s0 = it.value() + shift() + (m_visual == Visual::Settle ? glideValue(it.key()) : 0.0) - paintedX(it.key());
                found = true;
            }
        }
    }
    m_g0.clear();
    m_catch.clear();
    m_glide.clear();
    m_seen.clear();
    m_ghosts.clear();
    for (EffectWindow *w : effects->stackingOrder()) {
        m_g0.insert(w, paintedX(w));
    }
    m_s0 = s0;
    m_d0 = -s0; // the script's view starts where the picture is
    m_pos = 0.0;
    // the script's begin needs its poll first, a round trip and a layout pass, often several frames: until it arrives
    // the swipe is painted with the scroll, windows and parking that the last begin said, which rarely change between
    // two swipes (a swipe that lands on a picture still held or settling goes on with that one). Without them the
    // windows stood still and then jumped to where the fingers had got to
    m_began = m_known;
    m_bridgeSince = m_began ? nowSeconds() : 0.0;
    // Drag first: setCatchUp compares what was painted with windowOffset(), which reads shift(), and that is the settle's
    // (still the old view, a screen width away) until the state is Drag. The windows then flew in from a whole travel away
    m_visual = Visual::Drag;
    m_visualId = m_id;
    if (m_began) {
        setCatchUp(painted);
    }
    effects->setProperty("kiriSwipeVisual", true);
}

void SwipeEffect::stopVisual()
{
    m_visual = Visual::Off;
    if (m_settlingFlag) {
        m_settlingFlag = false;
        effects->setProperty("kiriSwipeSettling", false);
    }
    m_g0.clear();
    m_catch.clear();
    m_glide.clear();
    m_seen.clear();
    m_ghosts.clear();
    m_began = false;
    effects->setProperty("kiriSwipeVisual", false);
    effects->addRepaintFull();
}

double SwipeEffect::shift() const
{
    switch (m_visual) {
    case Visual::Drag:
        return m_s0 - m_scale * m_pos;
    case Visual::Held:
    case Visual::Fade:
        return m_sEnd;
    case Visual::Settle:
        return m_sEnd - (m_spring.value(m_frameTime - m_since) - m_springFrom);
    case Visual::Off:
        break;
    }
    return 0.0;
}

bool SwipeEffect::scrolls(EffectWindow *w) const
{
    return m_ids.contains(plainId(w->internalId().toString())) || w->caption().startsWith(QLatin1String("kiri-ring-"));
}

// how far the window has to be painted from its frame: where the swipe says it belongs minus where it is
double SwipeEffect::windowOffset(EffectWindow *w) const
{
    double offset = 0.0;
    const auto it = m_g0.constFind(w);
    if (it != m_g0.constEnd() && scrolls(w) && m_visual != Visual::Fade) {
        offset = it.value() + shift() + (m_visual == Visual::Settle ? glideValue(w) : 0.0) - paintedX(w);
    }
    const auto c = m_catch.constFind(w);
    if (c != m_catch.constEnd()) {
        // smoothstep: no step at its start or end, and at most 1.5 times the average speed in between
        const double p = m_catchSince < 0.0 ? 0.0 : std::clamp((m_frameTime - m_catchSince) / CatchUpTime, 0.0, 1.0);
        offset += c.value() * (1.0 - p * p * (3.0 - 2.0 * p));
    }
    return offset;
}

// each window glides from where it is painted now (painted: offset from its frame, a missing one is at its frame) to
// where windowOffset() says from now on
void SwipeEffect::setCatchUp(const QHash<EffectWindow *, double> &painted)
{
    m_catch.clear();
    // it starts with the next frame: the screen may not have been painted for a while, and the first frame after this
    // still shows the window where it was
    m_catchSince = -1.0;
    for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
        const double difference = painted.value(it.key(), 0.0) - windowOffset(it.key());
        if (std::abs(difference) >= 0.5) {
            m_catch.insert(it.key(), difference);
        }
    }
}

// a window the script parked below the screens is painted at its height in view, clipped to its output by kiri_decorations
double SwipeEffect::parkLift(EffectWindow *w) const
{
    if (m_park <= 0.0 || !m_g0.contains(w) || !scrolls(w)) {
        return 0.0;
    }
    const auto screens = effects->virtualScreenGeometry();
    return w->frameGeometry().top() >= screens.y() + screens.height() ? m_park : 0.0;
}

bool SwipeEffect::command(const QString &json)
{
    const QJsonObject o = QJsonDocument::fromJson(json.toUtf8()).object();
    const QString m = o.value(QStringLiteral("m")).toString();
    // a call about an older swipe (its end arrived after a newer swipe had begun) must not act on the newer one's picture
    if (o.contains(QStringLiteral("id")) && o.value(QStringLiteral("id")).toInt() != m_visualId) {
        return false;
    }
    if (m == QLatin1String("begin")) {
        // a flick can end before this call arrives: the picture is then held and still has to follow the release
        if (m_visual != Visual::Drag && !(m_visual == Visual::Held && (!m_began || m_bridgeSince > 0.0))) {
            return false;
        }
        // what is painted until now, with what the last begin said (nothing when there was none)
        QHash<EffectWindow *, double> painted;
        if (m_began) {
            for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
                painted.insert(it.key(), windowOffset(it.key()));
            }
        }
        m_bridgeSince = 0.0;
        m_scale = o.value(QStringLiteral("scale")).toDouble();
        m_park = o.value(QStringLiteral("park")).toDouble(0.0);
        m_ids.clear();
        for (const QJsonValue &v : o.value(QStringLiteral("ids")).toArray()) {
            m_ids.insert(plainId(v.toString()));
        }
        const bool off = qEnvironmentVariableIsSet("KIRI_SWIPE_NOVISUAL"); // for measuring what the script alone does
        m_began = !off;
        m_known = !off;
        if (m_visual == Visual::Held) {
            // the fingers were lifted before: the held picture is where the view is with this begin's scale
            m_sEnd = m_s0 - m_scale * m_pos;
        }
        if (m_began) {
            // a window that scrolls now and did not, or the other way round, or another scale: no jump at the hand-over
            setCatchUp(painted);
        }
        qCDebug(KIRI_SWIPE) << "begin" << m_scale << m_ids.size() << "catch-up" << m_catch.size();
        effects->addRepaintFull();
        return !off;
    }
    if (m == QLatin1String("release") && m_began && (m_visual == Visual::Held || m_visual == Visual::Drag)) {
        const double from = o.value(QStringLiteral("from")).toDouble();
        const double to = o.value(QStringLiteral("to")).toDouble();
        if (m_visual == Visual::Drag) {
            m_sEnd = shift();
        }
        qCDebug(KIRI_SWIPE) << "release" << std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        // niri's horizontal-view-movement (a spring 1.0 / 800 / 0.0001 by default), slowed down or off like niri's clock
        // says
        const double scale = NiriAnim::config().timeScale();
        m_spring = NiriAnim::config().horizontalViewMovement.make(from, to, o.value(QStringLiteral("v")).toDouble(), scale > 0 ? 1.0 / scale : 1.0);
        if (scale <= 0) {
            m_spring = NiriAnim::Anim::off(to, to);
        }
        m_springFrom = from;
        m_springTo = to;
        m_glide.clear();
        m_seen.clear();
        for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
            m_seen.insert(it.key(), it.key()->frameGeometry().x());
        }
        m_since = m_frameTime = nowSeconds();
        m_visual = Visual::Settle;
        effects->addRepaintFull();
        return true;
    }
    if (m == QLatin1String("cancel")) {
        stopVisual();
        return true;
    }
    return false;
}

void SwipeEffect::prePaintScreen(ScreenPrePaintData &data)
{
    m_frameTime = nowSeconds();
    pruneGhosts();
    for (auto it = m_glide.begin(); it != m_glide.end(); ++it) {
        if (it->since < 0.0) {
            it->since = m_frameTime;
        }
    }
    checkRelayout();
    // kiri_motion animates what the layout changes besides the position (sizes, heights) once the view only settles
    const bool settling = m_visual == Visual::Settle;
    if (settling != m_settlingFlag) {
        m_settlingFlag = settling;
        effects->setProperty("kiriSwipeSettling", settling);
    }
    if (m_bridgeSince > 0.0 && m_frameTime - m_bridgeSince > BridgeTimeout) {
        // the script did not take this swipe over (Plasma mode, or a swipe it does not scroll): what the last begin said
        // is not trusted any more, and the windows glide back to their places instead of staying where they were put
        m_bridgeSince = 0.0;
        m_known = false;
        if (m_began && (m_visual == Visual::Drag || m_visual == Visual::Held)) {
            QHash<EffectWindow *, double> painted;
            for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
                painted.insert(it.key(), windowOffset(it.key()));
            }
            m_sEnd = shift();
            m_visual = Visual::Fade;
            setCatchUp(painted);
        } else {
            m_began = false;
        }
        effects->addRepaintFull();
    }
    if (m_catchSince < 0.0) {
        m_catchSince = m_frameTime;
    }
    if (m_visual == Visual::Held && m_frameTime - m_since > HeldTimeout) {
        stopVisual();
    }
    if (m_visual != Visual::Off && m_began) {
        data.mask |= PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;
    }
    if (m_visual != Visual::Off) {
        if (KIRI_SWIPE().isDebugEnabled()) {
            QString line;
            for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
                if (scrolls(it.key())) {
                    line += QStringLiteral(" %1=%2/%3").arg(it.key()->caption().left(8)).arg(it.key()->frameGeometry().x() + (m_began ? windowOffset(it.key()) : 0.0), 0, 'f', 0).arg(it.key()->frameGeometry().x(), 0, 'f', 0);
                }
            }
            qCDebug(KIRI_SWIPE) << "paint" << std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() / 1000 << line;
        }
    }
    effects->prePaintScreen(data);
}

void SwipeEffect::prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data)
{
    if (m_visual != Visual::Off && m_began && (windowOffset(w) != 0.0 || parkLift(w) != 0.0)) {
        data.setTransformed();
    }
    effects->prePaintWindow(view, w, data);
}

// Applied in paintWindow so that blur effects, which blur in drawWindow, see where the window is painted
KIRI_PAINT_RET SwipeEffect::paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data)
{
    if (m_visual != Visual::Off && m_began) {
        data.setXTranslation(data.xTranslation() + windowOffset(w));
        data.setYTranslation(data.yTranslation() - parkLift(w));
    }
    return effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data);
}

void SwipeEffect::postPaintScreen()
{
    if (m_visual == Visual::Settle && m_frameTime - m_since >= m_spring.duration() && !glidesActive()) {
        // the script has long moved the windows to where the spring ends. Where a relayout since then has left a window
        // painted away from its frame, it glides over instead of jumping when the picture stops
        QHash<EffectWindow *, double> painted;
        bool apart = false;
        for (auto it = m_g0.cbegin(); it != m_g0.cend(); ++it) {
            const double offset = windowOffset(it.key());
            painted.insert(it.key(), offset);
            apart = apart || std::abs(offset) >= 0.5;
        }
        if (apart && m_began) {
            m_sEnd = shift();
            m_visual = Visual::Fade;
            setCatchUp(painted);
        } else {
            stopVisual();
        }
    } else if (m_visual == Visual::Fade && m_frameTime - m_catchSince >= CatchUpTime) {
        stopVisual(); // back where they are
    } else if (m_visual != Visual::Off) {
        effects->addRepaintFull();
    }
    effects->postPaintScreen();
}

} // namespace KWin
