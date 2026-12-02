#include "universal_application_controller.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QDir>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    const QString scriptPath = temp.filePath("controller-smoke.sh");
    QFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly)) return 1;
    script.write(QByteArray::fromHex("23212f62696e2f73680a6563686f20756e6976657273616c2d636f6e74726f6c6c65722d746573740a"));
    script.close();
    QFile::setPermissions(scriptPath, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);

    UniversalApplicationController controller;
    const QString prefix = temp.filePath("managed-prefix");
    if (!QDir().mkpath(prefix)) return 1;
    QFile registry(QDir(prefix).filePath("system.reg"));
    if (!registry.open(QIODevice::WriteOnly)) return 1;
    registry.write("WINE REGISTRY Version 2"); registry.close();
    if (!controller.setWinePrefixPath(prefix)) { std::cerr << "FAIL: accept valid managed Wine prefix" << char(10); return 1; }
    const QString prefixLink = temp.filePath("managed-prefix-link");
    if (!QFile::link(prefix, prefixLink) || controller.setWinePrefixPath(prefixLink)) { std::cerr << "FAIL: reject symlinked managed Wine prefix" << char(10); return 1; }
    if (controller.setWinePrefixPath(temp.filePath("missing-prefix"))) { std::cerr << "FAIL: reject missing managed Wine prefix" << char(10); return 1; }
    if (!controller.setWinePrefixPath(QString())) { std::cerr << "FAIL: clear managed Wine prefix" << char(10); return 1; }
    const QVariantMap inspection = controller.inspectFile(scriptPath);
    if (!inspection.value(QStringLiteral("valid")).toBool() || inspection.value(QStringLiteral("format")).toString() != QStringLiteral("shell-script") || !inspection.value(QStringLiteral("launchSupported")).toBool()) {
        std::cerr << "FAIL: controller inspection" << char(10);
        return 1;
    }

    QEventLoop loop;
    QObject::connect(&controller, &UniversalApplicationController::runningChanged, &loop, [&] { if (!controller.running()) loop.quit(); });
    if (!controller.launchFile(scriptPath)) {
        std::cerr << "FAIL: controller did not start the script" << char(10);
        return 1;
    }
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    if (controller.running() || !controller.output().contains(QStringLiteral("universal-controller-test")) || !controller.status().contains(QStringLiteral("successfully"))) {
        std::cerr << "FAIL: controller process completion/output" << char(10);
        return 1;
    }
    std::cout << "PASS: universal application controller process launch" << char(10);

    const QString longScriptPath = temp.filePath("controller-cancel.sh");
    QFile longScript(longScriptPath);
    if (!longScript.open(QIODevice::WriteOnly)) return 1;
    longScript.write("#!/bin/sh\ntrap 'echo graceful-stop; exit 0' TERM\nwhile :; do sleep 0.1; done\n");
    longScript.close();
    QFile::setPermissions(longScriptPath, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);
    QEventLoop cancelLoop;
    QObject::connect(&controller, &UniversalApplicationController::runningChanged, &cancelLoop, [&] { if (!controller.running()) cancelLoop.quit(); });
    if (!controller.launchFile(longScriptPath)) { std::cerr << "FAIL: start cancellable process" << char(10); return 1; }
    QTimer::singleShot(250, &controller, &UniversalApplicationController::cancel);
    QTimer::singleShot(5000, &cancelLoop, &QEventLoop::quit);
    cancelLoop.exec();
    if (controller.running() || !controller.status().contains(QStringLiteral("cancelled")) || !controller.output().contains(QStringLiteral("graceful-stop"))) {
        std::cerr << "FAIL: graceful process cancellation" << char(10);
        return 1;
    }
    std::cout << "PASS: graceful process cancellation" << char(10);
    return 0;
}
