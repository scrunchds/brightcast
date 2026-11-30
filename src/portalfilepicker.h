#pragma once

#include <QObject>
#include <QStringList>

class PortalFilePicker : public QObject
{
    Q_OBJECT
public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    Q_INVOKABLE QString openFile(const QString &title, const QStringList &mimeTypes = {});
    Q_INVOKABLE QString saveFile(const QString &title, const QString &currentName = QString());
};
