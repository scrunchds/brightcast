#pragma once

#include <QStringList>

class QCoreApplication;
class Backend;

class Cli
{
public:
    static bool isCli(const QStringList &arguments);
    static int run(QCoreApplication &app, Backend &backend, const QStringList &arguments);
};
