// Which Mod+middle presses a `pointerBinds` entry takes from the drag (effect-cpp/common/PointerGrab.h middleIsBound).
// Run: sh tools/test-pointer-grab.sh (needs the KWin, KF6 Config and Qt6 development files)
#include "PointerGrab.h"

#include <cstdio>

static int failures = 0;
static void check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

int main()
{
    using PointerGrab::middleIsBound;
    const Qt::KeyboardModifiers meta = Qt::MetaModifier;
    const Qt::KeyboardModifiers metaShift = Qt::MetaModifier | Qt::ShiftModifier;
    const QString shiftBind = QStringLiteral("Meta+WheelScrollDown=desktop-next@150\nMeta+Shift+MouseMiddle=window-toggle-floating");
    check(!middleIsBound(shiftBind, meta), "Meta+Shift+MouseMiddle leaves Meta+middle to the drag");
    check(middleIsBound(shiftBind, metaShift), "Meta+Shift+MouseMiddle takes Meta+Shift+middle");
    const QString metaBind = QStringLiteral("Meta+MouseMiddle=window-close");
    check(middleIsBound(metaBind, meta), "Meta+MouseMiddle takes Meta+middle");
    check(middleIsBound(metaBind, meta | Qt::KeypadModifier), "non-key modifier bits are ignored");
    check(!middleIsBound(metaBind, metaShift), "Meta+MouseMiddle leaves Meta+Shift+middle to the drag");
    check(middleIsBound(QStringLiteral("Meta + Shift + MouseMiddle=window-close"), metaShift), "spaces around the keys");
    check(!middleIsBound(QStringLiteral("MouseMiddle=window-close"), meta), "a plain MouseMiddle bind leaves Meta+middle to the drag");
    check(!middleIsBound(QStringLiteral("Meta+MouseLeft=window-close"), meta), "other buttons don't count");
    check(!middleIsBound(QStringLiteral("Meta+MouseBack+MouseMiddle=window-close"), meta), "an entry KWin never gets (a held button) takes nothing");
    check(!middleIsBound(QStringLiteral("Meta+MouseMiddle="), meta), "an entry with no action takes nothing");
    check(!middleIsBound(QString(), meta), "no binds");
    return failures ? 1 : 0;
}
