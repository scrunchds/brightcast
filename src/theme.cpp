#include "theme.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

static QString defaultThemeFile()
{
    return QDir::homePath() + "/.local/state/omarchy/current/theme/colors.toml";
}

Theme::Theme(QObject *parent)
    : Theme(defaultThemeFile(), parent)
{
}

Theme::Theme(QString themeFile, QObject *parent)
    : QObject(parent), m_themeFile(std::move(themeFile))
{
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Theme::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Theme::reload);
    reload();
}

QColor Theme::accent() const { return m_accent; }
int Theme::radius() const { return m_radius; }
QColor Theme::bgColor() const { return m_bgColor; }
QColor Theme::fgColor() const { return m_fgColor; }

void Theme::reload()
{
    QColor accent("#FFD60A");
    QColor bg("#111111");
    QColor fg("#F5F5F5");
    QFile file(m_themeFile);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString text = QString::fromUtf8(file.readAll());
        const QRegularExpression colorRe(R"((accent|background|foreground|bg|fg)\s*=\s*[\"'](#[0-9A-Fa-f]{6,8})[\"'])");
        auto it = colorRe.globalMatch(text);
        while (it.hasNext()) {
            const auto match = it.next();
            const QString key = match.captured(1);
            const QColor color(match.captured(2));
            if (!color.isValid())
                continue;
            if (key == "accent") accent = color;
            else if (key == "background" || key == "bg") bg = color;
            else if (key == "foreground" || key == "fg") fg = color;
        }
    }
    const int radius = readHyprlandRadius();
    const bool dirty = accent != m_accent || bg != m_bgColor || fg != m_fgColor || radius != m_radius;
    m_accent = accent;
    m_bgColor = bg;
    m_fgColor = fg;
    m_radius = radius;
    armWatcher();
    if (dirty)
        emit changed();
}

void Theme::armWatcher()
{
    const QStringList files = m_watcher.files();
    if (!files.isEmpty())
        m_watcher.removePaths(files);
    const QStringList dirs = m_watcher.directories();
    if (!dirs.isEmpty())
        m_watcher.removePaths(dirs);
    if (QFile::exists(m_themeFile))
        m_watcher.addPath(m_themeFile);
    const QFileInfo info(m_themeFile);
    if (info.dir().exists())
        m_watcher.addPath(info.dir().absolutePath());
}

int Theme::readHyprlandRadius() const
{
    QProcess hyprctl;
    hyprctl.start("hyprctl", {"getoption", "decoration:rounding"});
    if (!hyprctl.waitForFinished(300))
        return 0;
    const QString output = QString::fromUtf8(hyprctl.readAllStandardOutput());
    const QRegularExpression re(R"(int:\s*([0-9]+))");
    const auto match = re.match(output);
    if (!match.hasMatch())
        return 0;
    return match.captured(1).toInt();
}
