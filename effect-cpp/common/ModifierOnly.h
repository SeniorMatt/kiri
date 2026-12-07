/*
    Cancels a pending modifier-only shortcut (Plasma's "Meta alone opens the launcher"). License: GPL-3.0-or-later.

    KGlobalAccelD fires such a shortcut when the modifier is released and nothing else happened in between. KWin tells it
    about key presses and pointer buttons, but not about touchpad gestures, so a gesture done while Meta is held let the
    launcher pop up when Meta was released. GlobalShortcutsManager::cancelModiferOnlySequence() (what KWin itself calls for
    tablet buttons) is not exported, so the member it works on is reached through an explicit instantiation (which is
    exempt from access checks) and the same call is made here.
*/
#pragma once

#include "globalshortcuts.h"
#include "input.h"

#include <QMetaObject>
#include <QObject>

#if !defined(KIRI_KWIN_OLD) && !defined(KIRI_NO_MODIFIER_ONLY)
#include <kglobalacceld.h>
#endif

namespace KiriModifierOnly
{
#if KWIN_BUILD_GLOBALSHORTCUTS && !defined(KIRI_NO_MODIFIER_ONLY)
#ifdef KIRI_KWIN_OLD
// KWin 6.6 and 6.7: a slot of the platform plugin (KGlobalAccelInterface, a QObject)
using Member = KGlobalAccelInterface *KWin::GlobalShortcutsManager::*;
#else
using Member = std::unique_ptr<KGlobalAccelD> KWin::GlobalShortcutsManager::*;
#endif

template<typename Tag, typename Tag::type M>
struct Rob
{
    friend typename Tag::type steal(Tag)
    {
        return M;
    }
};
struct ManagerTag
{
    using type = Member;
    friend type steal(ManagerTag);
};
#ifdef KIRI_KWIN_OLD
template struct Rob<ManagerTag, &KWin::GlobalShortcutsManager::m_kglobalAccelInterface>;
#else
template struct Rob<ManagerTag, &KWin::GlobalShortcutsManager::m_kglobalAccel>;
#endif
#endif

// Meta (or any modifier) pressed and released alone no longer counts as "alone" after this
inline void cancel()
{
#if KWIN_BUILD_GLOBALSHORTCUTS && !defined(KIRI_NO_MODIFIER_ONLY)
    if (!KWin::input() || !KWin::input()->shortcuts()) {
        return;
    }
    KWin::GlobalShortcutsManager *manager = KWin::input()->shortcuts();
#ifdef KIRI_KWIN_OLD
    if (auto *interface = manager->*steal(ManagerTag{})) {
        QMetaObject::invokeMethod(reinterpret_cast<QObject *>(interface), "cancelModiferOnlySequence");
    }
#else
    if (const auto &accel = manager->*steal(ManagerTag{})) {
        accel->resetModifierOnlyState();
    }
#endif
#endif
}
}
