#include "universal_app_engine.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTextStream>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTextStream out(stdout), err(stderr);
    const bool nativeMode = argc >= 3 && QString::fromLocal8Bit(argv[2]) == QStringLiteral("--native");
    if (argc != 2 && !nativeMode) { err << "usage: universal-app-runtime-smoke <windows-executable> | <native-linux-app> --native [args...]\n"; return 2; }
    const auto capabilities = wtl::RuntimeCapabilities::detect();
    if (!nativeMode && (capabilities.wine.isEmpty() || capabilities.winePrefix.isEmpty())) {
        const QString requestedPrefix = qEnvironmentVariable("WINEPREFIX");
        const QFileInfo prefixInfo(requestedPrefix);
        const QFileInfo registry(QDir(requestedPrefix).filePath(QStringLiteral("system.reg")));
        err << "Wine runtime diagnostics: wine=" << capabilities.wine
            << " WINEPREFIX=" << requestedPrefix
            << " exists=" << prefixInfo.exists()
            << " isDir=" << prefixInfo.isDir()
            << " isSymLink=" << prefixInfo.isSymLink()
            << " canonicalPrefix=" << prefixInfo.canonicalFilePath()
            << " systemRegExists=" << registry.isFile()
            << " systemRegSymLink=" << registry.isSymLink()
            << " systemRegCanonicalParent=" << registry.canonicalPath() << "\n";
        err << "Wine or a valid isolated WINEPREFIX is unavailable.\n"; return 3;
    }
    const auto info = wtl::UniversalAppEngine::inspect(QString::fromLocal8Bit(argv[1]));
    if (nativeMode) {
        if (info.path.isEmpty() || info.format != wtl::ApplicationFormat::NativeElf) {
            err << "The native smoke target is not a recognized ELF executable: " << info.path << "\n"; return 4;
        }
        const auto nativePlan = wtl::UniversalAppEngine::planLaunch(info, capabilities);
        if (!nativePlan.supported || nativePlan.backend != wtl::RuntimeBackend::Native) {
            err << "Universal App Engine refused the native Linux launch: " << nativePlan.error << "\n"; return 5;
        }
        QProcess nativeProcess;
        auto nativeEnvironment = QProcessEnvironment::systemEnvironment();
        for (auto it = nativePlan.environment.cbegin(); it != nativePlan.environment.cend(); ++it)
            nativeEnvironment.insert(it.key(), it.value());
        nativeProcess.setProcessEnvironment(nativeEnvironment);
        nativeProcess.setProgram(nativePlan.program);
        auto nativeArguments = nativePlan.arguments;
        for (int n = 3; n < argc; ++n) nativeArguments.push_back(QString::fromLocal8Bit(argv[n]));
        nativeProcess.setArguments(nativeArguments);
        nativeProcess.start();
        if (!nativeProcess.waitForStarted(15000)) {
            err << "Engine-launched native Linux GUI app did not start: " << nativeProcess.errorString() << "\n"; return 6;
        }
        if (nativeProcess.waitForFinished(2500)) {
            err << "Engine-launched native Linux GUI app exited before the smoke window remained visible: " << nativeProcess.exitCode() << "\n";
            err << nativeProcess.readAllStandardError(); return 7;
        }
        nativeProcess.terminate();
        if (!nativeProcess.waitForFinished(2500)) { nativeProcess.kill(); nativeProcess.waitForFinished(2500); }
        out << "Universal App Engine launched a native Linux GUI application and it remained alive.\n";
        return 0;
    }
    if (info.path.isEmpty() || info.format != wtl::ApplicationFormat::WindowsExecutable) {
        err << "The runtime fixture is not a recognized Windows executable: " << info.path << "\n"; return 4;
    }
    const auto plan = wtl::UniversalAppEngine::planLaunch(info, capabilities);
    if (!plan.supported || plan.backend != wtl::RuntimeBackend::Wine) {
        err << "Universal App Engine refused the isolated Wine launch: " << plan.error << "\n"; return 5;
    }
    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment();
    for (auto it = plan.environment.cbegin(); it != plan.environment.cend(); ++it) environment.insert(it.key(), it.value());
    process.setProcessEnvironment(environment);
    process.setProgram(plan.program);
    process.setArguments(plan.arguments);
    process.start();
    if (!process.waitForStarted(15000)) {
        err << "Engine-launched Wine did not start: " << process.errorString() << "\n"; return 6;
    }
    if (process.waitForFinished(5000)) {
        err << "Engine-launched Notepad exited before the GUI smoke window: " << process.exitCode() << "\n";
        err << process.readAllStandardError(); return 7;
    }
    process.terminate();
    if (!process.waitForFinished(2500)) { process.kill(); process.waitForFinished(2500); }
    out << "Universal App Engine launched Wine Notepad with the selected isolated prefix and it remained alive.\n";
    return 0;
}
