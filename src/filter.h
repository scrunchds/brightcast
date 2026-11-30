#pragma once

#include <QColor>
#include <QImage>
#include <QObject>
#include <QVariantMap>

class Filter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString id READ id CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QVariantMap parameters READ parameters WRITE setParameters NOTIFY parametersChanged)
public:
    explicit Filter(QString id, QString name, QObject *parent = nullptr);
    QString id() const;
    QString name() const;
    QVariantMap parameters() const;
    void setParameters(const QVariantMap &parameters);
    virtual QImage apply(const QImage &image) const;

signals:
    void parametersChanged();

protected:
    QVariantMap m_parameters;

private:
    QString m_id;
    QString m_name;
};

class FilterRegistry : public QObject
{
    Q_OBJECT
public:
    explicit FilterRegistry(QObject *parent = nullptr);
    Q_INVOKABLE QStringList availableFilters() const;
    Q_INVOKABLE QVariantMap defaultsFor(const QString &id) const;
    QImage applyAll(const QImage &image, const QVariantMap &filterParameters) const;
};
