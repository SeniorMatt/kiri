#include "KwinVersion.h"
#include "DecorationsEffect.h"

namespace KiriDecorations
{
KWIN_EFFECT_FACTORY_SUPPORTED(Effect, "metadata.json", return kiriKwinMatches() && Effect::supported();)
}

#include "plugin.moc"
