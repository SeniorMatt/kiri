/*
    Kiri: finds out whether a blur effect will blur a window. License: GPL-3.0-or-later.

    True when the app asked for blur, or Better Blur DX is set to force blur for the window's class (the same match as its
    window_manager.cpp, read from its kwinrc group).
*/
#pragma once

#include <QElapsedTimer>
#include <algorithm>
#include <cmath>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <KConfigGroup>
#include <KSharedConfig>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <QFileInfo>
#include <QStandardPaths>
#include <window.h>
#if __has_include(<wayland/surface.h>)
#include <wayland/surface.h>
#define KIRI_SURFACE_BLUR 1
#endif

namespace KWin
{

class BlurMatch
{
public:
    // a blur effect is loaded at all
    static bool anyBlurEffect()
    {
        return effects->isEffectLoaded(QStringLiteral("blur")) || effects->isEffectLoaded(QStringLiteral("better_blur_dx"));
    }

    // KWin's blur settings turned into its passes the way its BlurEffect::reconfigure does (plugins/blur/blur.cpp): the
    // dual Kawase iterations (1 to 4) and offset for the strength, the saturation (1 = unchanged) and the noise strength.
    // KWin's defaults: strength 15, noise 5, saturation 150. Better Blur DX is the same blur with its own settings group
    struct Passes
    {
        int iterations = 4;
        double offset = 8;
        double saturation = 1.5;
        int noise = 5;
    };
    static Passes passes()
    {
        const bool better = effects->isEffectLoaded(QStringLiteral("better_blur_dx"));
        const auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"), KConfig::NoGlobals);
        const KConfigGroup group = config->group(better ? QStringLiteral("Effect-better-blur-dx") : QStringLiteral("Effect-blur"));
        const int strength = std::clamp(group.readEntry("BlurStrength", 15), 1, 15);
        // {minOffset, maxOffset} per downsample iteration; the 15 strength steps are spread over them by their offset range
        static const float offsets[4][2] = {{1.0, 2.0}, {2.0, 3.0}, {2.0, 5.0}, {3.0, 8.0}};
        float offsetSum = 0;
        for (const auto &o : offsets) {
            offsetSum += o[1] - o[0];
        }
        int remaining = 15;
        int step = 0;
        Passes result;
        for (int i = 0; i < 4; i++) {
            int count = std::ceil((offsets[i][1] - offsets[i][0]) / offsetSum * 15);
            remaining -= count;
            if (remaining < 0) {
                count += remaining;
            }
            for (int j = 1; j <= count; j++) {
                if (++step == strength) {
                    result.iterations = i + 1;
                    result.offset = offsets[i][0] + (offsets[i][1] - offsets[i][0]) / count * j;
                }
            }
        }
        result.saturation = std::max(0, group.readEntry("Saturation", 150)) / 100.0;
        result.noise = std::max(0, group.readEntry("NoiseStrength", 5));
        return result;
    }

    bool blurs(EffectWindow *w)
    {
        const bool stock = effects->isEffectLoaded(QStringLiteral("blur"));
        const bool better = effects->isEffectLoaded(QStringLiteral("better_blur_dx"));
        if (!stock && !better) {
            return false;
        }
#ifdef KIRI_SURFACE_BLUR
#ifdef KIRI_KWIN_66
        // 6.6: the surface has a blur object while the client asks for blur (an empty region means all of it)
        if (const auto *surface = w->surface(); surface && surface->blur()) {
            return true;
        }
#else
        if (const auto *surface = w->surface(); surface && !surface->blurRegion().isEmpty()) {
            return true;
        }
#endif
#endif
        if (!better || !w->window()) {
            return false;
        }
        // kwinrc is looked at every 2 s at most, and read again only when it changed: the file is not touched while the
        // overview animates (parsing it on the compositor thread, from a disk a compile is busy with, took many frames)
        if (!m_read.isValid() || m_read.elapsed() > 2000) {
            m_read.start();
            const QFileInfo info(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kwinrc"));
            const qint64 stamp = info.exists() ? info.lastModified().toMSecsSinceEpoch() * 4099 + info.size() : 0;
            if (m_loaded && stamp == m_stamp) {
                return matchesWindow(w);
            }
            m_stamp = stamp;
            m_loaded = true;
            const auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"), KConfig::NoGlobals);
            config->reparseConfiguration();
            const KConfigGroup group = config->group(QStringLiteral("Effect-better-blur-dx"));
            m_classes.clear();
            m_patterns.clear();
            for (const QString &line : group.readEntry("WindowClasses", QStringLiteral("class1\nclass2\nclass3")).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
                if (line.length() >= 2 && line.startsWith(QLatin1Char('/')) && line.endsWith(QLatin1Char('/'))) {
                    const QRegularExpression regex(line.sliced(1, line.length() - 2));
                    if (regex.isValid()) {
                        m_patterns.append(regex);
                    }
                } else {
                    m_classes.append(line == QLatin1String("$blank") ? QString() : line);
                }
            }
            m_whitelist = group.readEntry("BlurMatching", true);
        }
        return matchesWindow(w);
    }

private:
    bool matchesWindow(EffectWindow *w) const
    {
        const QString resourceClass = w->window()->resourceClass();
        const QString resourceName = w->window()->resourceName();
        bool matches = m_classes.contains(resourceClass) || m_classes.contains(resourceName);
        for (const QRegularExpression &regex : std::as_const(m_patterns)) {
            matches = matches || regex.match(resourceClass).hasMatch() || regex.match(resourceName).hasMatch();
        }
        return matches == m_whitelist;
    }

    qint64 m_stamp = 0;
    bool m_loaded = false;
    QElapsedTimer m_read;
    QStringList m_classes;
    QList<QRegularExpression> m_patterns;
    bool m_whitelist = true;
};

} // namespace KWin
