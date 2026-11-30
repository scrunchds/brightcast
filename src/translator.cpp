#include "translator.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

Translator::Translator(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Translator::reload);
    reload();
    const QString langPath = QDir::homePath() + "/.config/omarchy/language";
    if (QFile::exists(langPath))
        m_watcher.addPath(langPath);
}

QString Translator::language() const { return m_language; }

bool Translator::rightToLeft() const
{
    return QLocale(m_language).textDirection() == Qt::RightToLeft;
}

QString Translator::t(const QString &source) const
{
    return m_catalog.value(source, source);
}

void Translator::reload()
{
    const QString next = readLanguage();
    const bool changed = next != m_language;
    m_language = next;
    QLocale locale(m_language);
    QLocale::setDefault(locale);
    if (qGuiApp)
        qGuiApp->setLayoutDirection(locale.textDirection());
    loadCatalog();
    if (changed)
        emit languageChanged();
}

QString Translator::readLanguage() const
{
    QFile file(QDir::homePath() + "/.config/omarchy/language");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return "en";
    const QString value = QString::fromUtf8(file.readAll()).trimmed();
    return value.isEmpty() ? QStringLiteral("en") : value;
}

void Translator::loadCatalog()
{
    m_catalog.clear();
    for (const QString &code : fallbacksFor(m_language)) {
        QFile file(":" + QStringLiteral("/i18n/") + code + ".json");
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (!m_catalog.contains(it.key()))
                m_catalog.insert(it.key(), it.value().toString(it.key()));
        }
    }
}

QStringList Translator::fallbacksFor(const QString &language) const
{
    QStringList codes;
    codes << language;
    const int dash = language.indexOf('-');
    if (dash > 0)
        codes << language.left(dash);
    if (!codes.contains("en"))
        codes << "en";
    return codes;
}
