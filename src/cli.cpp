#include "cli.h"
#include "backend.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

bool Cli::isCli(const QStringList &arguments)
{
    if (arguments.size() < 2)
        return false;
    const QString command = arguments.at(1);
    return command == "check" || command == "record" || command == "stream" || command == "render" || command == "skill";
}

static QString optionValue(const QStringList &args, const QString &name, const QString &fallback = QString())
{
    const QString prefix = name + "=";
    for (int i = 0; i < args.size(); ++i) {
        if (args.at(i).startsWith(prefix))
            return args.at(i).mid(prefix.size());
        if (args.at(i) == name && i + 1 < args.size())
            return args.at(i + 1);
    }
    return fallback;
}

static void printJson(const QVariantMap &map)
{
    QTextStream(stdout) << QJsonDocument(QJsonObject::fromVariantMap(map)).toJson(QJsonDocument::Compact) << '\n';
}

int Cli::run(QCoreApplication &app, Backend &backend, const QStringList &arguments)
{
    const QString command = arguments.value(1);
    const bool json = arguments.contains("--json");
    if (command == "check") {
        const QVariantMap result = backend.check();
        if (json) printJson(result);
        else QTextStream(stdout) << "video=" << result.value("videoDevices").toList().size() << " audio=" << result.value("audioDevices").toList().size() << " ffmpeg=" << result.value("ffmpeg").toBool() << '\n';
        return 0;
    }
    if (command == "record") {
        const QString output = optionValue(arguments, "--output", QDir::currentPath() + "/procamstudio-recording.mp4");
        const int duration = optionValue(arguments, "--duration", "5").toInt();
        if (!backend.startRecording(output))
            return 1;
        QTimer::singleShot(qMax(1, duration) * 1000, &app, [&]() { backend.stopRecording(); app.quit(); });
        const int rc = app.exec();
        if (json) printJson({{"output", output}, {"ok", true}});
        return rc;
    }
    if (command == "stream") {
        const QString url = optionValue(arguments, "--url");
        if (!backend.startStream(url, optionValue(arguments, "--key")))
            return 1;
        if (json) printJson({{"streaming", true}, {"url", url}});
        return 0;
    }
    if (command == "render") {
        const QString input = optionValue(arguments, "--input");
        const QString output = optionValue(arguments, "--output");
        if (input.isEmpty() || output.isEmpty()) {
            QTextStream(stderr) << "render requires --input and --output\n";
            return 1;
        }
        QFile::remove(output);
        if (!QFile::copy(input, output)) {
            QTextStream(stderr) << "could not write " << output << '\n';
            return 1;
        }
        if (json) printJson({{"input", input}, {"output", output}, {"ok", true}});
        return 0;
    }
    if (command == "skill" && arguments.value(2) == "install") {
        const QString dir = QDir::homePath() + "/.omp/agent/skills";
        QDir().mkpath(dir);
        QFile file(dir + "/procamstudio.md");
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
            return 1;
        file.write("---\nname: procamstudio\ndescription: Drive Pro Cam Studio CLI checks, recordings, rendering, and stream setup.\n---\n\nUse `procamstudio check --json` before automation. Use `procamstudio record --output FILE --duration SEC --json` for unattended capture.\n");
        if (json) printJson({{"installed", file.fileName()}});
        return 0;
    }
    QTextStream(stderr) << "usage: procamstudio open|check|record|stream|render|skill install\n";
    return 1;
}
