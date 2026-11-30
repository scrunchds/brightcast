#include "portalfilepicker.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingReply>
#include <QUrl>

PortalFilePicker::PortalFilePicker(QObject *parent)
    : QObject(parent)
{
}

QString PortalFilePicker::openFile(const QString &title, const QStringList &mimeTypes)
{
    Q_UNUSED(mimeTypes)
    QDBusInterface portal("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser", QDBusConnection::sessionBus());
    if (!portal.isValid())
        return {};
    QVariantMap options;
    options.insert("multiple", false);
    const QDBusMessage reply = portal.call("OpenFile", QString(), title, options);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return {};
    return reply.arguments().first().toString();
}

QString PortalFilePicker::saveFile(const QString &title, const QString &currentName)
{
    QDBusInterface portal("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser", QDBusConnection::sessionBus());
    if (!portal.isValid())
        return {};
    QVariantMap options;
    if (!currentName.isEmpty())
        options.insert("current_name", currentName);
    const QDBusMessage reply = portal.call("SaveFile", QString(), title, options);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return {};
    return reply.arguments().first().toString();
}
