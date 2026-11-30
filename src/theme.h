#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>

class Theme : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(QColor bgColor READ bgColor NOTIFY changed)
    Q_PROPERTY(QColor fgColor READ fgColor NOTIFY changed)
public:
    explicit Theme(QObject *parent = nullptr);
    explicit Theme(QString themeFile, QObject *parent = nullptr);
    QColor accent() const;
    int radius() const;
    QColor bgColor() const;
    QColor fgColor() const;
    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void armWatcher();
    int readHyprlandRadius() const;
    QString m_themeFile;
    QFileSystemWatcher m_watcher;
    QColor m_accent = QColor("#FFD60A");
    QColor m_bgColor = QColor("#111111");
    QColor m_fgColor = QColor("#F5F5F5");
    int m_radius = 0;
};
