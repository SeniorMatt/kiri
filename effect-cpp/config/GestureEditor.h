/*
    The visual editor for the setting gestureBinds (the touchpad gesture binds): one row per bind, drawn over the plain text box,
    which stays the single source of truth (KConfig saving, defaults and the "changed" state keep working on it). Every edit
    rewrites the text; a change of the text (reset, load, typing in the text view) reloads the rows.
    Lines the parser does not accept stay as they are, in a row of their own; comments are kept too, out of sight.
    The grammar is the one of GestureBinds.h (keep both in step).
    License: GPL-3.0-or-later.
*/
#pragma once

#include <KColorScheme>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "GestureBinds.h"

namespace KiriGestureEditor
{

struct Named
{
    const char *name;
    const char *label;
};

// the follow-the-fingers actions come first; the others are the Kiri shortcut names (keep in step with
// src/lib/keyBindings/definition.ts)
inline const QList<Named> &actionTable()
{
    static const QList<Named> table = {
        {"view-scroll", "View: scroll (follows the fingers)"},
        {"desktop-switch", "Desktop: switch (follows the fingers)"},
        {"overview", "Overview: open (follows the fingers on up or down)"},
        {"window-drag", "Window: drag (follows the fingers)"},
        {"window-toggle-floating", "Window: toggle floating"},
        {"window-switch-focus-floating-tiling", "Focus: switch between floating and tiled"},
        {"focus-left", "Focus: column left"},
        {"focus-right", "Focus: column right"},
        {"focus-up", "Focus: window up"},
        {"focus-down", "Focus: window down"},
        {"focus-next", "Focus: next window"},
        {"focus-previous", "Focus: previous window"},
        {"focus-start", "Focus: first column"},
        {"focus-end", "Focus: last column"},
        {"focus-column-right-or-first", "Focus: column right or first"},
        {"focus-column-left-or-last", "Focus: column left or last"},
        {"focus-window-down-or-column-left", "Focus: window down or column left"},
        {"focus-window-down-or-column-right", "Focus: window down or column right"},
        {"focus-window-up-or-column-left", "Focus: window up or column left"},
        {"focus-window-up-or-column-right", "Focus: window up or column right"},
        {"focus-window-top", "Focus: top window"},
        {"focus-window-bottom", "Focus: bottom window"},
        {"focus-window-down-or-top", "Focus: window down or top"},
        {"focus-window-up-or-bottom", "Focus: window up or bottom"},
        {"focus-window-or-desktop-down", "Focus: window or desktop down"},
        {"focus-window-or-desktop-up", "Focus: window or desktop up"},
        {"focus-window-previous", "Focus: previous-used window"},
        {"focus-window-previous-workspace", "Focus: previous-used window on this desktop"},
        {"focus-window-previous-output", "Focus: previous-used window on this screen"},
        {"focus-window-previous-app", "Focus: previous-used window of the same app"},
        {"focus-window-previous-workspace-app", "Focus: previous-used window of the same app on this desktop"},
        {"focus-window-previous-output-app", "Focus: previous-used window of the same app on this screen"},
        {"focus-floating", "Focus: floating windows"},
        {"focus-tiling", "Focus: tiled windows"},
        {"window-move-left", "Move: window left"},
        {"window-move-right", "Move: window right"},
        {"window-consume-or-expel-left", "Move: consume or expel window left"},
        {"window-consume-or-expel-right", "Move: consume or expel window right"},
        {"window-consume-into-column", "Move: consume window into column"},
        {"window-expel-from-column", "Move: expel window from column"},
        {"window-move-up", "Move: window up"},
        {"window-move-down", "Move: window down"},
        {"window-move-up-no-focus", "Move: window up, keep the focus in place"},
        {"window-move-down-no-focus", "Move: window down, keep the focus in place"},
        {"window-move-down-or-to-desktop-down", "Move: window down or to desktop below"},
        {"window-move-up-or-to-desktop-up", "Move: window up or to desktop above"},
        {"window-swap-left", "Move: swap window left"},
        {"window-swap-right", "Move: swap window right"},
        {"window-swap-left-no-focus", "Move: swap window left, keep the focus in place"},
        {"window-swap-right-no-focus", "Move: swap window right, keep the focus in place"},
        {"window-move-to-floating", "Window: move to floating layer"},
        {"window-move-to-tiling", "Window: move to tiled layer"},
        {"column-display-normal", "Column: display normal"},
        {"column-display-tabbed", "Column: display tabbed"},
        {"column-center-visible", "Scroll: center visible columns"},
        {"window-height-increase", "Height: increase"},
        {"window-height-decrease", "Height: decrease"},
        {"desktop-previous-used", "Desktop: go to last used"},
        {"window-move-next", "Move: window to next position"},
        {"window-move-previous", "Move: window to previous position"},
        {"window-move-start", "Move: window to start"},
        {"window-move-end", "Move: window to end"},
        {"window-height-increase-up", "Height: increase upwards"},
        {"window-height-increase-down", "Height: increase downwards"},
        {"column-toggle-tabbed", "Column: toggle tabbed"},
        {"column-move-left", "Move: column left"},
        {"column-move-right", "Move: column right"},
        {"column-move-start", "Move: column to start"},
        {"column-move-end", "Move: column to end"},
        {"column-move-left-no-focus", "Move: column left, keep the focus in place"},
        {"column-move-right-no-focus", "Move: column right, keep the focus in place"},
        {"column-move-start-no-focus", "Move: column to start, keep the focus in place"},
        {"column-move-end-no-focus", "Move: column to end, keep the focus in place"},
        {"column-move-to-next-desktop", "Desktop: move column to next"},
        {"column-move-to-previous-desktop", "Desktop: move column to previous"},
        {"column-move-to-next-desktop-no-focus", "Desktop: move column to next, stay on this one"},
        {"column-move-to-previous-desktop-no-focus", "Desktop: move column to previous, stay on this one"},
        {"window-move-to-next-desktop", "Desktop: move window to next"},
        {"window-move-to-previous-desktop", "Desktop: move window to previous"},
        {"window-move-to-next-desktop-no-focus", "Desktop: move window to next, stay on this one"},
        {"window-move-to-previous-desktop-no-focus", "Desktop: move window to previous, stay on this one"},
        {"column-width-increase", "Width: increase"},
        {"column-width-decrease", "Width: decrease"},
        {"column-width-fit-increase", "Width: increase to fit visible columns"},
        {"column-width-fit-decrease", "Width: decrease to fit visible columns"},
        {"column-width-maximize", "Width: toggle maximized"},
        {"window-tile-left", "Window: tile to the left half"},
        {"window-tile-right", "Window: tile to the right half"},
        {"window-tile-up", "Window: tile to the full width"},
        {"window-tile-down", "Window: untile"},
        {"window-maximize-to-edges", "Window: toggle maximized to edges"},
        {"column-width-minimize", "Width: minimize"},
        {"cycle-preset-widths", "Width: next preset"},
        {"cycle-preset-widths-reverse", "Width: previous preset"},
        {"column-width-expand", "Width: expand to available space"},
        {"window-height-cycle-presets", "Height: next preset"},
        {"window-height-cycle-presets-reverse", "Height: previous preset"},
        {"window-height-reset", "Height: reset"},
        {"columns-width-equalize", "Width: equalize visible columns"},
        {"columns-squeeze-left", "Scroll: squeeze left column onto screen"},
        {"columns-squeeze-right", "Scroll: squeeze right column onto screen"},
        {"grid-scroll-focused", "Scroll: center focused window"},
        {"grid-scroll-left-column", "Scroll: one column left"},
        {"grid-scroll-right-column", "Scroll: one column right"},
        {"grid-scroll-left", "Scroll: left"},
        {"grid-scroll-right", "Scroll: right"},
        {"grid-scroll-start", "Scroll: to start"},
        {"grid-scroll-end", "Scroll: to end"},
        {"screen-switch", "Screen: gather all columns on this screen"},
        {"focus-monitor-left", "Screen: focus left"},
        {"column-move-to-monitor-left", "Screen: move column left"},
        {"window-move-to-monitor-left", "Screen: move window left"},
        {"focus-monitor-right", "Screen: focus right"},
        {"column-move-to-monitor-right", "Screen: move column right"},
        {"window-move-to-monitor-right", "Screen: move window right"},
        {"focus-monitor-up", "Screen: focus up"},
        {"column-move-to-monitor-up", "Screen: move column up"},
        {"window-move-to-monitor-up", "Screen: move window up"},
        {"focus-monitor-down", "Screen: focus down"},
        {"column-move-to-monitor-down", "Screen: move column down"},
        {"window-move-to-monitor-down", "Screen: move window down"},
        {"focus-monitor-next", "Screen: focus next"},
        {"column-move-to-monitor-next", "Screen: move column next"},
        {"window-move-to-monitor-next", "Screen: move window next"},
        {"focus-monitor-previous", "Screen: focus previous"},
        {"column-move-to-monitor-previous", "Screen: move column previous"},
        {"window-move-to-monitor-previous", "Screen: move window previous"},
        {"tail-move-to-next-desktop", "Desktop: move this and later columns to next"},
        {"tail-move-to-previous-desktop", "Desktop: move this and later columns to previous"},
        {"desktop-next", "Desktop: go to next"},
        {"desktop-previous", "Desktop: go to previous"},
        {"desktop-move-down", "Desktop: move down"},
        {"desktop-move-up", "Desktop: move up"},
        {"column-move-to-new-desktop-below", "Move column to a new desktop below this one"},
        {"column-move-to-new-desktop-above", "Move column to a new desktop above this one"},
        {"window-move-to-new-desktop-below", "Move window to a new desktop below this one"},
        {"window-move-to-new-desktop-above", "Move window to a new desktop above this one"},
        {"column-move-to-new-desktop-below-no-focus", "Desktop: move column to new below, stay on this one"},
        {"column-move-to-new-desktop-above-no-focus", "Desktop: move column to new above, stay on this one"},
        {"window-move-to-new-desktop-below-no-focus", "Desktop: move window to new below, stay on this one"},
        {"window-move-to-new-desktop-above-no-focus", "Desktop: move window to new above, stay on this one"},
        {"unset-desktop-name", "Remove the name of the current desktop (niri's unset-workspace-name)"},
        {"window-close", "Window: close"},
        {"window-toggle-rule-opacity", "Window: toggle rule opacity"},
        {"window-toggle-fullscreen", "Window: toggle full-screen"},
        {"window-toggle-windowed-fullscreen", "Window: toggle windowed full-screen"},
        {"window-set-fullscreen", "Window: set full-screen"},
        {"window-unset-fullscreen", "Window: unset full-screen (also windowed full-screen)"},
        {"window-set-windowed-fullscreen", "Window: set windowed full-screen"},
        {"window-unset-windowed-fullscreen", "Window: unset windowed full-screen"},
        {"window-set-maximized-to-edges", "Window: set maximized to edges"},
        {"window-unset-maximized-to-edges", "Window: unset maximized to edges"},
        {"overview", "Overview: toggle"},
        {"settings-toggle", "Kiri: Toggle settings"},
        {"show-hotkey-overlay", "Kiri: Show hotkey overlay"},
        {"overview-open", "Overview: open"},
        {"overview-close", "Overview: close"},
    };
    return table;
}

inline const QList<Named> &triggerTable()
{
    static const QList<Named> table = {
        {"Left", "Swipe left"}, {"Right", "Swipe right"}, {"Up", "Swipe up"}, {"Down", "Swipe down"},
        {"Horizontal", "Swipe left or right"}, {"Vertical", "Swipe up or down"}, {"Any", "Swipe any direction"},
        {"PinchIn", "Pinch in"}, {"PinchOut", "Pinch out"},
    };
    return table;
}

inline const QList<Named> &modifierTable()
{
    static const QList<Named> table = {
        {"Meta", "Meta"}, {"Ctrl", "Ctrl"}, {"Alt", "Alt"}, {"Shift", "Shift"}, {"MouseLeft", "Mouse left"},
        {"MouseRight", "Mouse right"}, {"MouseMiddle", "Mouse middle"}, {"MouseBack", "Mouse back"}, {"MouseForward", "Mouse forward"},
    };
    return table;
}

inline bool continuousAction(const QString &action)
{
    return action == QLatin1String("view-scroll") || action == QLatin1String("desktop-switch") || action == QLatin1String("window-drag");
}

// the triggers an action can have
inline QStringList allowedTriggers(const QString &action)
{
    if (action == QLatin1String("view-scroll")) {
        return {QStringLiteral("Horizontal")};
    }
    if (action == QLatin1String("desktop-switch")) {
        return {QStringLiteral("Vertical")};
    }
    if (action == QLatin1String("window-drag")) {
        return {QStringLiteral("Any")};
    }
    QStringList out = {QStringLiteral("Left"), QStringLiteral("Right"), QStringLiteral("Up"), QStringLiteral("Down")};
    if (action != QLatin1String("overview")) {
        out << QStringLiteral("Horizontal");
    }
    out << QStringLiteral("Vertical") << QStringLiteral("PinchIn") << QStringLiteral("PinchOut");
    return out;
}

// "overview" on "up or down" follows the fingers, the rest of the actions only run
inline bool following(const QString &action, const QString &trigger)
{
    return continuousAction(action) || (action == QLatin1String("overview") && trigger == QLatin1String("Vertical"));
}

inline QString triggerName(KiriGestures::Trigger trigger)
{
    using T = KiriGestures::Trigger;
    switch (trigger) {
    case T::Left: return QStringLiteral("Left");
    case T::Right: return QStringLiteral("Right");
    case T::Up: return QStringLiteral("Up");
    case T::Down: return QStringLiteral("Down");
    case T::Horizontal: return QStringLiteral("Horizontal");
    case T::Vertical: return QStringLiteral("Vertical");
    case T::PinchIn: return QStringLiteral("PinchIn");
    case T::PinchOut: return QStringLiteral("PinchOut");
    case T::Any: break;
    }
    return QStringLiteral("Any");
}

// the picture of a gesture: a touchpad, the fingers on it and the way they move
class Glyph : public QWidget
{
public:
    explicit Glyph(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(60, 42);
    }

    void set(int fingers, const QString &trigger)
    {
        m_fingers = fingers;
        m_trigger = trigger;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor ink = palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText);
        QColor faint = ink;
        faint.setAlphaF(0.55);
        p.setPen(QPen(faint, 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(1.5, 1.5, width() - 3, height() - 3), 7, 7);

        const double cx = width() / 2.0;
        const double cy = 16;
        QPen pen(ink, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        const bool horizontal = m_trigger == QLatin1String("Left") || m_trigger == QLatin1String("Right") || m_trigger == QLatin1String("Horizontal");
        const bool vertical = m_trigger == QLatin1String("Up") || m_trigger == QLatin1String("Down") || m_trigger == QLatin1String("Vertical");
        const bool both = m_trigger == QLatin1String("Horizontal") || m_trigger == QLatin1String("Vertical");
        if (horizontal) {
            const bool right = m_trigger == QLatin1String("Right");
            const QPointF a(cx - 17, cy), b(cx + 17, cy);
            if (both) {
                arrow(p, a, b, true);
                arrow(p, b, a, true);
            } else {
                arrow(p, right ? a : b, right ? b : a, true);
            }
        } else if (vertical) {
            const bool down = m_trigger == QLatin1String("Down");
            const QPointF a(cx, cy - 10), b(cx, cy + 10);
            if (both) {
                arrow(p, a, b, true);
                arrow(p, b, a, true);
            } else {
                arrow(p, down ? a : b, down ? b : a, true);
            }
        } else if (m_trigger == QLatin1String("PinchIn") || m_trigger == QLatin1String("PinchOut")) {
            const bool in = m_trigger == QLatin1String("PinchIn");
            for (const int sign : {-1, 1}) {
                const QPointF outer(cx + sign * 13, cy + sign * 8), inner(cx + sign * 3, cy + sign * 2);
                arrow(p, in ? outer : inner, in ? inner : outer, true);
            }
        } else {
            for (const QPointF d : {QPointF(1, 0), QPointF(-1, 0), QPointF(0, 1), QPointF(0, -1)}) {
                arrow(p, QPointF(cx, cy) + d * 3, QPointF(cx, cy) + QPointF(d.x() * 15, d.y() * 10), true);
            }
        }
        // the fingers
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        const double step = 8;
        const double x0 = cx - step * (m_fingers - 1) / 2.0;
        for (int i = 0; i < m_fingers; ++i) {
            p.drawEllipse(QPointF(x0 + i * step, height() - 10), 2.8, 2.8);
        }
    }

private:
    static void arrow(QPainter &p, const QPointF &from, const QPointF &to, bool head)
    {
        p.drawLine(from, to);
        if (!head) {
            return;
        }
        const QLineF line(to, from);
        const double angle = line.angle();
        for (const double turn : {28.0, -28.0}) {
            QLineF side(to, to + QPointF(1, 0));
            side.setLength(4.5);
            side.setAngle(angle + turn);
            p.drawLine(to, side.p2());
        }
    }

    int m_fingers = 3;
    QString m_trigger;
};

// one line of the text: a bind, a line that does not parse, or a comment (not shown)
class Row : public QFrame
{
public:
    enum Kind { Bind, Invalid, Comment };

    Kind kind = Bind;
    QString raw;
    bool touched = false;
    int fingers = 4;
    QStringList mods;
    QString trigger = QStringLiteral("Left");
    QString action;
    QString repeat; // "", "once" or the step
    bool loading = false;

    Glyph *glyph = nullptr;
    QComboBox *fingersBox = nullptr;
    QComboBox *triggerBox = nullptr;
    QToolButton *modsButton = nullptr;
    QComboBox *actionBox = nullptr;
    QComboBox *repeatBox = nullptr;
    QSpinBox *stepSpin = nullptr;
    QToolButton *removeButton = nullptr;
    QLineEdit *rawEdit = nullptr;
    QLabel *warnIcon = nullptr;

    explicit Row(QWidget *parent)
        : QFrame(parent)
    {
    }

    QString id() const
    {
        QStringList sorted = mods;
        sorted.sort();
        return sorted.join(QLatin1Char('+')) + QLatin1Char('|') + QString::number(fingers) + QLatin1Char('|') + trigger;
    }

    QString line() const
    {
        if (kind != Bind || !touched) {
            return raw;
        }
        QStringList keys;
        for (const Named &m : modifierTable()) {
            if (mods.contains(QLatin1String(m.name))) {
                keys << QLatin1String(m.name);
            }
        }
        keys << QString::number(fingers);
        const bool pinch = trigger.startsWith(QLatin1String("Pinch"));
        keys << (pinch ? trigger : (trigger == QLatin1String("Any") ? QStringLiteral("Swipe") : QStringLiteral("Swipe") + trigger));
        QString out = keys.join(QLatin1Char('+')) + QLatin1Char('=') + action;
        if (!repeat.isEmpty() && !following(action, trigger)) {
            out += QLatin1Char('@') + repeat;
        }
        return out;
    }
};

class Editor : public QWidget
{
public:
    Editor(QPlainTextEdit *text, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_text(text)
    {
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);

        auto *intro = new QHBoxLayout;
        auto *note = new QLabel(tr("Each row binds a touchpad gesture to an action."));
        note->setWordWrap(true);
        intro->addWidget(note, 1);
        m_helpButton = new QToolButton;
        m_helpButton->setText(QStringLiteral("?"));
        m_helpButton->setCheckable(true);
        m_helpButton->setAutoRaise(true);
        m_helpButton->setToolTip(tr("Show the full description of the gesture binds"));
        intro->addWidget(m_helpButton);
        outer->addLayout(intro);
        m_help = new QLabel(text->toolTip());
        m_help->setTextFormat(Qt::PlainText);
        m_help->setWordWrap(true);
        m_help->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_help->hide();
        outer->addWidget(m_help);
        connect(m_helpButton, &QToolButton::toggled, m_help, &QWidget::setVisible);
        text->setToolTip(QString());

        m_rows = new QWidget;
        m_rowsLayout = new QVBoxLayout(m_rows);
        m_rowsLayout->setContentsMargins(0, 0, 0, 0);
        m_rowsLayout->setSpacing(2);
        outer->addWidget(m_rows);
        outer->addWidget(text); // the text view takes the place of the rows while "Edit as text" is on
        text->hide();

        auto *buttons = new QHBoxLayout;
        m_add = new QPushButton(QIcon::fromTheme(QStringLiteral("list-add")), tr("Add gesture"));
        m_reset = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-undo")), tr("Reset to defaults"));
        m_asText = new QCheckBox(tr("Edit as text"));
        m_asText->setToolTip(tr("Show the plain text of the binds, one per line, instead of the rows"));
        buttons->addWidget(m_add);
        buttons->addWidget(m_reset);
        buttons->addStretch();
        buttons->addWidget(m_asText);
        outer->addLayout(buttons);

        connect(m_add, &QPushButton::clicked, this, [this] { addRow(); });
        connect(m_reset, &QPushButton::clicked, this, [this] { m_text->setPlainText(KiriGestures::defaultBinds()); });
        connect(m_asText, &QCheckBox::toggled, this, [this](bool on) {
            m_rows->setVisible(!on);
            m_add->setEnabled(!on);
            m_text->setVisible(on);
            if (!on) {
                load();
            }
        });
        connect(m_text, &QPlainTextEdit::textChanged, this, [this] {
            if (!m_syncing && !m_asText->isChecked()) {
                load();
            }
        });
        load();
    }

private:
    static QString tr(const char *s)
    {
        return QCoreApplication::translate("KiriGestureEditor", s);
    }

    // rows from the text
    void load()
    {
        for (Row *row : std::as_const(m_list)) {
            row->hide();
            m_rowsLayout->removeWidget(row);
            row->deleteLater();
        }
        m_list.clear();
        const QStringList lines = m_text->toPlainText().split(QRegularExpression(QStringLiteral("[;\r\n]")));
        for (const QString &raw : lines) {
            const QString line = raw.trimmed();
            if (line.isEmpty()) {
                continue;
            }
            Row *row = makeRow(line);
            m_list << row;
            m_rowsLayout->addWidget(row);
            if (row->kind == Row::Comment) {
                row->hide();
            }
        }
        refreshWarnings();
    }

    Row *makeRow(const QString &line)
    {
        auto *row = new Row(m_rows);
        row->raw = line;
        if (line.startsWith(QLatin1Char('#'))) {
            row->kind = Row::Comment;
            return row;
        }
        const KiriGestures::Settings parsed = KiriGestures::parse(line);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(4, 2, 4, 2);
        if (!parsed.errors.isEmpty() || parsed.binds.size() != 1) {
            row->kind = Row::Invalid;
            row->warnIcon = new QLabel;
            row->warnIcon->setPixmap(QIcon::fromTheme(QStringLiteral("dialog-warning")).pixmap(22, 22));
            row->warnIcon->setFixedSize(60, 42);
            row->warnIcon->setAlignment(Qt::AlignCenter);
            row->rawEdit = new QLineEdit(line);
            row->rawEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            row->removeButton = removeButton(row);
            row->setToolTip(tr("This line is not a valid gesture bind, so it does nothing. Edit it here or remove it; it is kept as it is."));
            layout->addWidget(row->warnIcon);
            layout->addWidget(row->rawEdit, 1);
            layout->addWidget(row->removeButton);
            connect(row->rawEdit, &QLineEdit::editingFinished, row, [this, row] {
                const QString text = row->rawEdit->text().trimmed();
                if (text == row->raw) {
                    return;
                }
                if (text.isEmpty()) {
                    remove(row);
                    return;
                }
                row->raw = text;
                write();
                const KiriGestures::Settings again = KiriGestures::parse(text);
                if (again.errors.isEmpty() && again.binds.size() == 1) {
                    QTimer::singleShot(0, this, [this] { load(); }); // it parses now: show it as a bind
                }
            });
            row->setAutoFillBackground(true);
            QPalette pal = row->palette();
            pal.setColor(QPalette::Window, KColorScheme(QPalette::Active, KColorScheme::View).background(KColorScheme::NeutralBackground).color());
            row->setPalette(pal);
            return row;
        }
        const KiriGestures::Bind &bind = parsed.binds.first();
        row->fingers = bind.fingers;
        row->trigger = triggerName(bind.trigger);
        row->action = bind.action;
        for (const Named &m : modifierTable()) {
            if (hasModifier(bind.modifiers, QLatin1String(m.name))) {
                row->mods << QLatin1String(m.name);
            }
        }
        row->repeat = bind.immediate ? (bind.step > 0 ? QString::number(bind.step) : QStringLiteral("once")) : QString();
        buildControls(row, layout);
        row->loading = true;
        populate(row);
        row->loading = false;
        return row;
    }

    static bool hasModifier(Qt::KeyboardModifiers modifiers, const QLatin1String &name)
    {
        using namespace KiriGestures;
        if (name == QLatin1String("Meta")) return modifiers & Qt::MetaModifier;
        if (name == QLatin1String("Ctrl")) return modifiers & Qt::ControlModifier;
        if (name == QLatin1String("Alt")) return modifiers & Qt::AltModifier;
        if (name == QLatin1String("Shift")) return modifiers & Qt::ShiftModifier;
        const Qt::MouseButtons buttons = buttonsOf(modifiers);
        if (name == QLatin1String("MouseLeft")) return buttons & Qt::LeftButton;
        if (name == QLatin1String("MouseRight")) return buttons & Qt::RightButton;
        if (name == QLatin1String("MouseMiddle")) return buttons & Qt::MiddleButton;
        if (name == QLatin1String("MouseBack")) return buttons & Qt::BackButton;
        return buttons & Qt::ForwardButton;
    }

    QToolButton *removeButton(Row *row)
    {
        auto *button = new QToolButton;
        button->setIcon(QIcon::fromTheme(QStringLiteral("edit-delete")));
        button->setToolTip(tr("Remove this gesture"));
        button->setAutoRaise(true);
        connect(button, &QToolButton::clicked, row, [this, row] { remove(row); });
        return button;
    }

    void buildControls(Row *row, QHBoxLayout *layout)
    {
        row->glyph = new Glyph;
        row->fingersBox = new QComboBox;
        for (int n = 3; n <= 5; ++n) {
            row->fingersBox->addItem(tr("%1 fingers").arg(n), n);
        }
        row->triggerBox = new QComboBox;
        row->modsButton = new QToolButton;
        row->modsButton->setPopupMode(QToolButton::InstantPopup);
        row->modsButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
        row->modsButton->setMinimumWidth(row->modsButton->fontMetrics().horizontalAdvance(QStringLiteral("Meta+Shift")) + 28);
        row->modsButton->setToolTip(tr("Keys or mouse buttons that must be held while you swipe"));
        auto *menu = new QMenu(row->modsButton);
        for (const Named &m : modifierTable()) {
            QAction *act = menu->addAction(tr(m.label));
            act->setCheckable(true);
            act->setData(QLatin1String(m.name));
            connect(act, &QAction::toggled, row, [this, row, act](bool on) {
                if (row->loading) {
                    return;
                }
                const QString name = act->data().toString();
                if (on && !row->mods.contains(name)) {
                    row->mods << name;
                } else if (!on) {
                    row->mods.removeAll(name);
                }
                row->touched = true;
                populate(row);
                write();
            });
        }
        row->modsButton->setMenu(menu);
        row->actionBox = new QComboBox;
        row->actionBox->setEditable(true);
        row->actionBox->setInsertPolicy(QComboBox::NoInsert);
        row->actionBox->setMinimumContentsLength(28);
        row->actionBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        for (const Named &a : actionTable()) {
            row->actionBox->addItem(tr(a.label), QLatin1String(a.name));
        }
        auto *completer = new QCompleter(row->actionBox->model(), row->actionBox);
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        completer->setFilterMode(Qt::MatchContains);
        row->actionBox->setCompleter(completer);
        row->repeatBox = new QComboBox;
        row->stepSpin = new QSpinBox;
        row->stepSpin->setRange(1, 9999);
        row->stepSpin->setValue(100);
        row->stepSpin->setSuffix(tr(" units"));
        row->removeButton = removeButton(row);

        layout->addWidget(row->glyph);
        layout->addWidget(row->fingersBox);
        layout->addWidget(row->triggerBox);
        layout->addWidget(row->modsButton);
        layout->addWidget(row->actionBox, 1);
        layout->addWidget(row->repeatBox);
        layout->addWidget(row->stepSpin);
        layout->addWidget(row->removeButton);

        connect(row->fingersBox, &QComboBox::currentIndexChanged, row, [this, row] {
            if (!row->loading) {
                row->fingers = row->fingersBox->currentData().toInt();
                edited(row);
            }
        });
        connect(row->triggerBox, &QComboBox::currentIndexChanged, row, [this, row] {
            if (!row->loading) {
                row->trigger = row->triggerBox->currentData().toString();
                edited(row);
            }
        });
        connect(row->repeatBox, &QComboBox::currentIndexChanged, row, [this, row] {
            if (!row->loading) {
                const QString mode = row->repeatBox->currentData().toString();
                row->repeat = mode == QLatin1String("step") ? QString::number(row->stepSpin->value()) : mode;
                edited(row);
            }
        });
        connect(row->stepSpin, &QSpinBox::valueChanged, row, [this, row](int value) {
            if (!row->loading) {
                row->repeat = QString::number(value);
                edited(row);
            }
        });
        auto commitAction = [this, row] {
            if (row->loading) {
                return;
            }
            const QString typed = row->actionBox->currentText().trimmed();
            int index = row->actionBox->findText(typed, Qt::MatchFixedString);
            if (index < 0) {
                index = row->actionBox->findData(typed);
            }
            if (index >= 0) {
                const QString name = row->actionBox->itemData(index).toString();
                if (name != row->action) {
                    row->action = name;
                    // a new action may not fit the old trigger or repeat
                    const QStringList allowed = allowedTriggers(name);
                    if (!allowed.contains(row->trigger)) {
                        row->trigger = allowed.first();
                    }
                    if (following(name, row->trigger)) {
                        row->repeat.clear();
                    }
                    edited(row);
                } else {
                    row->loading = true;
                    row->actionBox->setCurrentIndex(index);
                    row->loading = false;
                }
            } else {
                row->loading = true; // not an action: back to the old one
                setAction(row);
                row->loading = false;
            }
        };
        connect(row->actionBox, &QComboBox::activated, row, commitAction);
        connect(row->actionBox->lineEdit(), &QLineEdit::editingFinished, row, commitAction);
    }

    static void setAction(Row *row)
    {
        int index = row->actionBox->findData(row->action);
        if (index < 0) {
            row->actionBox->addItem(row->action, row->action); // a name outside the list stays as it is
            index = row->actionBox->count() - 1;
        }
        row->actionBox->setCurrentIndex(index);
    }

    // the controls show the fields; what an action allows limits the other controls
    void populate(Row *row)
    {
        const bool was = row->loading;
        row->loading = true;
        row->fingersBox->setCurrentIndex(qMax(0, row->fingersBox->findData(row->fingers)));
        row->triggerBox->clear();
        for (const QString &name : allowedTriggers(row->action)) {
            for (const Named &t : triggerTable()) {
                if (name == QLatin1String(t.name)) {
                    row->triggerBox->addItem(tr(t.label), name);
                }
            }
        }
        row->triggerBox->setCurrentIndex(qMax(0, row->triggerBox->findData(row->trigger)));
        row->triggerBox->setEnabled(row->triggerBox->count() > 1);
        setAction(row);
        row->repeatBox->clear();
        const bool follows = following(row->action, row->trigger);
        if (follows) {
            row->repeatBox->addItem(tr("Follows the fingers"), QString());
            row->repeatBox->setEnabled(false);
        } else {
            row->repeatBox->addItem(tr("Once, on release"), QString());
            row->repeatBox->addItem(tr("Once, at the threshold"), QStringLiteral("once"));
            row->repeatBox->addItem(tr("Every..."), QStringLiteral("step"));
            row->repeatBox->setEnabled(true);
            const bool step = !row->repeat.isEmpty() && row->repeat != QLatin1String("once");
            row->repeatBox->setCurrentIndex(step ? 2 : (row->repeat == QLatin1String("once") ? 1 : 0));
            if (step) {
                row->stepSpin->setValue(row->repeat.toInt());
            }
        }
        row->repeatBox->setToolTip(follows ? tr("The action follows your fingers; letting go early cancels it")
                                           : tr("On release: the action runs when you let go past the threshold. At the threshold: it runs as soon "
                                                "as the travel passes it. Every: it runs again for every this many units of travel."));
        row->stepSpin->setVisible(!follows && row->repeatBox->currentIndex() == 2);
        // the actions that need a trigger: "any direction" only for dragging
        QStringList labels;
        for (const Named &m : modifierTable()) {
            if (row->mods.contains(QLatin1String(m.name))) {
                labels << tr(m.label);
            }
        }
        row->modsButton->setText(labels.isEmpty() ? tr("None") : labels.join(QLatin1Char('+')));
        for (QAction *act : row->modsButton->menu()->actions()) {
            act->setChecked(row->mods.contains(act->data().toString()));
        }
        row->glyph->set(row->fingers, row->trigger);
        row->loading = was;
    }

    void edited(Row *row)
    {
        row->touched = true;
        populate(row);
        write();
    }

    void remove(Row *row)
    {
        m_list.removeOne(row);
        row->hide();
        m_rowsLayout->removeWidget(row);
        row->deleteLater();
        write();
    }

    void addRow()
    {
        // a free combination, 4 fingers first
        QString trigger = QStringLiteral("Left");
        int fingers = 4;
        bool found = false;
        for (const int n : {4, 5, 3}) {
            for (const QString &t : {QStringLiteral("Left"), QStringLiteral("Right"), QStringLiteral("Up"), QStringLiteral("Down"), QStringLiteral("PinchIn"), QStringLiteral("PinchOut")}) {
                bool used = false;
                for (const Row *r : std::as_const(m_list)) {
                    used = used || (r->kind == Row::Bind && r->mods.isEmpty() && r->fingers == n && r->trigger == t);
                }
                if (!used && !found) {
                    fingers = n;
                    trigger = t;
                    found = true;
                }
            }
        }
        QString action;
        for (const Named &a : actionTable()) {
            if (!following(QLatin1String(a.name), trigger)) {
                action = QLatin1String(a.name);
                break;
            }
        }
        const QString pinch = trigger.startsWith(QLatin1String("Pinch")) ? trigger : QStringLiteral("Swipe") + trigger;
        Row *row = makeRow(QString::number(fingers) + QLatin1Char('+') + pinch + QLatin1Char('=') + action);
        row->touched = true;
        m_list << row;
        m_rowsLayout->addWidget(row);
        write();
    }

    // the text from the rows
    void write()
    {
        QStringList lines;
        for (const Row *row : std::as_const(m_list)) {
            lines << row->line();
        }
        const QString text = lines.join(QLatin1Char('\n'));
        if (text != m_text->toPlainText()) {
            m_syncing = true;
            m_text->setPlainText(text);
            m_syncing = false;
        }
        refreshWarnings();
    }

    // a bind that repeats an earlier one is ignored by Kiri
    void refreshWarnings()
    {
        QSet<QString> seen;
        const QColor warn = KColorScheme(QPalette::Active, KColorScheme::View).background(KColorScheme::NeutralBackground).color();
        for (Row *row : std::as_const(m_list)) {
            if (row->kind != Row::Bind) {
                continue;
            }
            const bool dup = seen.contains(row->id());
            seen.insert(row->id());
            row->setAutoFillBackground(dup);
            QPalette pal = QApplication::palette();
            if (dup) {
                pal.setColor(QPalette::Window, warn);
            }
            row->setPalette(pal);
            row->setToolTip(dup ? tr("Same fingers, gesture and modifiers as a bind above: only the first one works.") : QString());
        }
    }

    QPlainTextEdit *m_text;
    QToolButton *m_helpButton = nullptr;
    QLabel *m_help = nullptr;
    QWidget *m_rows = nullptr;
    QVBoxLayout *m_rowsLayout = nullptr;
    QPushButton *m_add = nullptr;
    QPushButton *m_reset = nullptr;
    QCheckBox *m_asText = nullptr;
    QList<Row *> m_list;
    bool m_syncing = false;
};

} // namespace KiriGestureEditor
