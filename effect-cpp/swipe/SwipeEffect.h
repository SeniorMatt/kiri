/*
    Kiri touchpad swipe. License: GPL-3.0-or-later.

    KWin hands scripts a swipe only as `progress`, capped at 200 units of finger travel and split per direction.
    This effect spies on the input events instead (InputEventSpy sees every event, uncapped, and does not
    consume it) and keeps the niri state machine: three fingers (horizontal travel) or four (vertical travel, the overview), the axis is chosen once the travel
    reaches 16 units (copied from GNOME Shell by niri), and from then on every horizontal delta is queued.
    The Kiri script polls `poll()` over D-Bus (scripts cannot receive calls) and drives the view itself, but that
    takes a round trip and a layout pass per poll, so the effect also paints the windows where the fingers put
    them, every frame, by shifting each tiled window from where the script has put it to where the swipe says it
    belongs (the shift drops to zero as the script catches up). The script tells the effect the scroll per unit
    of travel and which windows scroll (`command` begin), and how the release settles (`command` release); the
    effect then runs the settle spring itself, while the script has already moved the windows to where it ends.
*/
#pragma once
#include "KwinCompat.h"

#include "effect/effect.h"
#include "input_event_spy.h"
#include "input.h"
#include "../common/NiriSwipe.h"

#include "../common/AnimConfig.h"

#include <QDBusConnection>
#include <QHash>
#include <QList>
#include <QSet>
#include <chrono>
#include <memory>
#include <QPointer>
#include <QPointF>
#include <QString>
#include <QVariantMap>
#include <QStringList>

namespace KWin
{

class SwipeEffect : public Effect, public InputEventSpy
{
    Q_OBJECT
public:
    SwipeEffect();
    ~SwipeEffect() override;

    static bool supported();

    void reconfigure(ReconfigureFlags flags) override;
    bool isActive() const override;
    int requestedEffectChainPosition() const override;
    void prePaintScreen(ScreenPrePaintData &data) override;
    void prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data) override;
    KIRI_PAINT_RET paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data) override;
    void postPaintScreen() override;

    void swipeGestureBegin(PointerSwipeGestureBeginEvent *event) override;
    void swipeGestureUpdate(PointerSwipeGestureUpdateEvent *event) override;
    void swipeGestureEnd(PointerSwipeGestureEndEvent *event) override;
    void swipeGestureCancelled(PointerSwipeGestureCancelEvent *event) override;

    // niri's Mod+middle drag (see ../common/PointerGrab.h): a horizontal drag scrolls the view like the 3-finger swipe, 1:1
    void pointerButton(PointerButtonEvent *event) override;
    void pointerMotion(PointerMotionEvent *event) override;
    bool consumesPointerButton(PointerButtonEvent *event);

public Q_SLOTS:
    // {"id":<swipe number>,"f":<fingers>,"phase":"i|p|h|v","end":<bool>,"ev":[[ms, dx or dy], ...]}; drains the queue.
    // i idle (no 3-finger swipe), p pending (axis not chosen yet), h horizontal, v vertical.
    Q_SCRIPTABLE QString poll();
    // {"m":"begin","scale":<scroll px per unit of travel, signed>,"ids":[<window ids that scroll>]}
    // {"m":"release","from":F,"to":T,"v":V} (scroll positions in px, V in px/s) or {"m":"cancel"}
    Q_SCRIPTABLE bool command(const QString &json);
    // {active, id, shift, s0, absolute, x0, ids}: the picture's place for kiri_overview (see the .cpp)
    Q_INVOKABLE QVariantMap viewState();

private:
    enum class Phase { Idle, Pending, Horizontal, Vertical };
    struct Sample { double ms; double dx; };
    void finish(std::chrono::microseconds time);
    QString snapshot(bool forceEnd) const;
    void stashPrevious();
    QStringList m_backlog; // ended swipes the script has not been told about yet
    int m_visualId = 0;    // the swipe the picture belongs to
    void performClick();

    // what is painted: every scrolling window at its frame x when the swipe locked + shift()
    // Fade: the script did not take the swipe, the windows glide back to their frames
    enum class Visual { Off, Drag, Held, Settle, Fade };
    // a relayout while the view settles (a window closed, opened or moved): every window keeps gliding where the settle was
    // taking it and eases over to where the new layout puts it, instead of jumping there when the settle ends
    struct Glide { double from = 0; double v0 = 0; double to = 0; double since = -1; }; // v0: px per second at the start
    void checkRelayout();
    QHash<EffectWindow *, double> m_seen; // each scrolling window's frame x as last looked at, while the view settles
    double glideValue(EffectWindow *w) const;
    double glideVelocity(EffectWindow *w) const;
    bool glidesActive() const;
    void pruneGhosts();
    QHash<EffectWindow *, Glide> m_glide;
    QHash<EffectWindow *, QPointer<EffectWindow>> m_ghosts; // closed windows that are still painted by an effect
    double m_springTo = 0;
    bool m_settlingFlag = false;
    void lockVisual();
    void stopVisual();
    double shift() const;
    double shiftAt(double frameTime) const;
    bool m_x0Valid = false;
    double m_x0 = 0.0; // the script's scroll at the swipe's start (its begin says)
    double windowOffset(EffectWindow *w) const;
    void setCatchUp(const QHash<EffectWindow *, double> &painted);
    double parkLift(EffectWindow *w) const;
    bool scrolls(EffectWindow *w) const;
    static double nowSeconds();

    Visual m_visual = Visual::Off;
    QHash<EffectWindow *, double> m_g0; // frame x of every window when the swipe locked
    QSet<QString> m_ids;
    bool m_began = false; // the swipe is painted: the script's begin arrived, or the last one's is used until it does
    bool m_known = false; // a begin arrived since the effect was loaded, and the script took every swipe since
    QHash<EffectWindow *, double> m_catch; // how far each window is still painted from windowOffset's place, fading out
    double m_catchSince = 0.0;
    double m_bridgeSince = 0.0; // a new swipe locked on a painted picture and waits for the script's begin since then
    double m_scale = 0.0;
    double m_park = 0.0; // how far below its place the script parks a window out of view (0: none)
    double m_pos = 0.0; // travel since the lock
    double m_s0 = 0.0;  // the shift when the swipe locked (a swipe that lands on a settling view)
    double m_sEnd = 0.0;
    double m_since = 0.0; // start of the Held / Settle state
    double m_frameTime = 0.0;
    NiriAnim::Anim m_spring;
    KConfigWatcher::Ptr m_animWatch; // niri's `animations` block (kwinrc [Script-kiri])
    double m_springFrom = 0.0;
    double m_d0 = 0.0; // reported to the script with the first events

    bool m_pointer = false;  // the swipe is a Mod+middle drag of the pointer, not fingers on the touchpad
    bool m_pointerSwipe = false; // the swipe that poll() reports is one
    bool m_consume = false;  // the middle button's press went to the drag, so its release does too
    class PointerFilter;
    std::unique_ptr<PointerFilter> m_filter;

    Phase m_phase = Phase::Idle;
    int m_fingers = 3;
    QPointF m_cumulative;
    bool m_natural = false;
    int m_id = 0;
    bool m_ended = false;
    QList<Sample> m_queue;
};

} // namespace KWin
