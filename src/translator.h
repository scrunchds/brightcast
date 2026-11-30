#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QVariantMap>

class Translator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)
    Q_PROPERTY(bool rightToLeft READ rightToLeft NOTIFY languageChanged)
public:
    explicit Translator(QObject *parent = nullptr);
    QString language() const;
    bool rightToLeft() const;
    Q_INVOKABLE QString t(const QString &source) const;
    Q_INVOKABLE void reload();

signals:
    void languageChanged();

private:
    QString readLanguage() const;
    void loadCatalog();
    QStringList fallbacksFor(const QString &language) const;
    QString m_language = "en";
    QHash<QString, QString> m_catalog;
    QFileSystemWatcher m_watcher;
};
