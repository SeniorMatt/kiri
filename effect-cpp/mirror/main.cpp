/*
    Kiri screencast mirror plugin entry. License: GPL-3.0-or-later.
*/
#include "MirrorEffect.h"

namespace KWin
{

KWIN_EFFECT_FACTORY_SUPPORTED(MirrorEffect,
                              "metadata.json",
                              return true;)

} // namespace KWin

#include "main.moc"
