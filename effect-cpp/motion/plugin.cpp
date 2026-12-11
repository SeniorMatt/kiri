#include "KwinVersion.h"
#include "MotionEffect.h"

namespace KiriMotion
{
KWIN_EFFECT_FACTORY_SUPPORTED(Effect, "metadata.json", return kiriKwinMatches() && Effect::supported();)
}

#include "plugin.moc"
