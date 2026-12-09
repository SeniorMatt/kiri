/*
    niri's `animations` block, as Kiri's settings keep it ([Script-kiri] in kwinrc, see src/lib/config/definition.ts):
    animationsOff, animationsSlowdown and one animation* text per animation (the format is in NiriAnim.h, Spec).
    Every effect plugin loads them into its own copy of NiriAnim::config() and reloads when kwinrc changes.
    License: GPL-3.0-or-later.
*/
#pragma once

#include "GestureBinds.h"
#include "NiriAnim.h"
#include "SettingsBackup.h"

#include <KConfigGroup>
#include <KConfigWatcher>
#include <KSharedConfig>

#include <QFileInfo>
#include <QObject>
#include <QStandardPaths>
#include <effect/effecthandler.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <vector>

namespace NiriAnim
{

// the touchpad gesture binds (kwinrc gestureBinds, see GestureBinds.h), loaded with the animations
inline KiriGestures::Settings &gestures()
{
    static KiriGestures::Settings settings;
    return settings;
}

namespace detail
{

inline void loadNow()
{
    auto file = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    file->reparseConfiguration();
    SettingsBackup::sync();
    const KConfigGroup g = file->group(QStringLiteral("Script-kiri"));
    static const Config defaults;
    Config &c = config();
    auto spec = [&g](const char *key, const Spec &fallback) {
        return Spec::parse(g.readEntry(key, QString()).toStdString(), fallback);
    };
    c.off = g.readEntry("animationsOff", false);
    c.gestureScroll = g.readEntry("gestureScroll", true);
    c.gestureDesktopSwitch = g.readEntry("gestureDesktopSwitch", true);
    c.gestureOverview = g.readEntry("gestureOverview", true);
    c.desktopSwitchSlideWallpaper = g.readEntry("desktopSwitchSlideWallpaper", true);
    {
        KiriGestures::Settings parsed = KiriGestures::parse(KiriGestures::migrate(g.readEntry("gestureBinds", KiriGestures::defaultBinds()),
                                                                                    c.gestureScroll, c.gestureDesktopSwitch, c.gestureOverview));
        parsed.threshold = std::max(1, g.readEntry("gestureDiscreteThreshold", 100));
        for (const QString &error : std::as_const(parsed.errors)) {
            qWarning("kiri gestureBinds: skipped %s", qPrintable(error));
        }
        gestures() = parsed;
    }
    c.slowdown = std::clamp(g.readEntry("animationsSlowdown", 1.0), 0.0, 1000.0);
    c.windowOpen = spec("animWindowOpen", defaults.windowOpen);
    c.windowClose = spec("animWindowClose", defaults.windowClose);
    c.horizontalViewMovement = spec("animHorizontalViewMovement", defaults.horizontalViewMovement);
    c.windowMovement = spec("animWindowMovement", defaults.windowMovement);
    c.windowResize = spec("animWindowResize", defaults.windowResize);
    c.workspaceSwitch = spec("animWorkspaceSwitch", defaults.workspaceSwitch);
    c.overviewOpenClose = spec("animOverviewOpenClose", defaults.overviewOpenClose);
    c.rebuild();
}

// what kwinrc looked like at the last load (modification time and size), and who wants to hear about a reload
struct Reloads
{
    struct Listener
    {
        QObject *owner;
        std::function<void()> run;
    };
    std::vector<Listener> listeners;
    qint64 stamp = -1;
    std::chrono::steady_clock::time_point lastCheck;
    bool busy = false;
};
inline Reloads &reloads()
{
    static Reloads r;
    return r;
}
inline qint64 kwinrcStamp()
{
    const QFileInfo info(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kwinrc"));
    return info.exists() ? info.lastModified().toMSecsSinceEpoch() * 4099 + info.size() : 0;
}

} // namespace detail

inline void refresh();

// The one place the settings are read: loads them again now, and tells every effect (see watch()) so that what it derived
// from them (clock speeds, caches) is made again. Effects call this from reconfigure() (the settings page sends it, see
// ReconfigureEffects.h) and the kconfig watcher calls it; refresh() calls it when kwinrc changed behind everyone's back.
inline void reload()
{
    detail::Reloads &r = detail::reloads();
    if (r.busy) {
        return;
    }
    refreshHook() = &refresh; // from the first load on, config() notices changes of kwinrc by itself
    r.busy = true;
    detail::loadNow();
    r.stamp = detail::kwinrcStamp();
    r.lastCheck = std::chrono::steady_clock::now();
    const auto listeners = r.listeners;
    for (const auto &l : listeners) {
        l.run();
    }
    r.busy = false;
}

// reloads when kwinrc changed since the last load (checked at most every 40 ms); config() and timeFactor() call it
inline void refresh()
{
    detail::Reloads &r = detail::reloads();
    if (r.busy) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (r.stamp >= 0 && now - r.lastCheck < std::chrono::milliseconds(40)) {
        return;
    }
    r.lastCheck = now;
    if (r.stamp < 0 || detail::kwinrcStamp() != r.stamp) {
        reload();
    }
}

// Loads the settings now and again whenever they change (by a kconfig notification, a reconfigure, or kwinrc changing on disk);
// `changed` runs after every reload, to make again what the effect derived from the settings. Keep the result alive.
inline KConfigWatcher::Ptr watch(QObject *parent, std::function<void()> changed = {})
{
    detail::Reloads &r = detail::reloads();
    if (changed) {
        r.listeners.push_back({parent, changed});
        QObject::connect(parent, &QObject::destroyed, [](QObject *gone) {
            auto &l = detail::reloads().listeners;
            l.erase(std::remove_if(l.begin(), l.end(), [gone](const detail::Reloads::Listener &x) { return x.owner == gone; }), l.end());
        });
    }
    reload();
    KConfigWatcher::Ptr watcher = KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kwinrc")));
    QObject::connect(watcher.data(), &KConfigWatcher::configChanged, parent, [](const KConfigGroup &group) {
        if (group.name() == QLatin1String("Script-kiri")) {
            reload();
        }
    });
    return watcher;
}

// the divisor of time for every animation: KWin's own animation speed times niri's slowdown; 0 when animations are off
inline double timeFactor()
{
    const double factor = KWin::effects->animationTimeFactor();
    const double scale = config().timeScale();
    return (factor <= 0 || scale <= 0) ? 0.0 : factor / scale;
}

// The divisor of time for what the fingers drive (the release, snap and deceleration after a touchpad gesture): niri's slowdown
// only. Neither the animations-off switch nor KWin's animation speed (AnimationDurationFactor) touches it, so a gesture feels
// the same with the animations on or off; the keyboard's animations keep honouring both (timeFactor()).
inline double gestureTimeFactor()
{
    return config().gestureFactor();
}

} // namespace NiriAnim

namespace NiriAnim
{
// for the debug D-Bus of every effect (tools/test-mode.sh): the setting this effect has loaded for an animation key, as text
inline QString debugAnim(const QString &key)
{
    return QString::fromStdString(config().describe(key.toStdString()));
}
} // namespace NiriAnim
