/*
    Tells Kiri's effects that kwinrc changed. The settings page writes through KConfigLoader, which sends no kconfig change
    notification, so the effects' KConfigWatchers never fire; KWin's own pages do the same call (Effects.reconfigureEffect),
    which runs Effect::reconfigure on the effect.
    License: GPL-3.0-or-later.
*/
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QString>
#include <QStringList>

namespace ReconfigureEffects
{

inline QStringList names()
{
    return {QStringLiteral("kiri_decorations"), QStringLiteral("kiri_motion"), QStringLiteral("kiri_swipe"), QStringLiteral("kiri_overview"),
            QStringLiteral("kiri_desktop_switch")};
}

inline void send()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }
    for (const QString &name : names()) {
        QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"), QStringLiteral("org.kde.kwin.Effects"),
                                                              QStringLiteral("reconfigureEffect"));
        message << name;
        bus.asyncCall(message);
    }
}

} // namespace ReconfigureEffects
