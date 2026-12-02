#include "universal_application_controller.h"
#include <QFileInfo>
#include <QDir>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>

UniversalApplicationController::UniversalApplicationController(QObject *parent) : QObject(parent) {
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { appendOutput(QString::fromLocal8Bit(m_process.readAllStandardOutput())); });
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] { appendOutput(QString::fromLocal8Bit(m_process.readAllStandardError())); });
    connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int code, QProcess::ExitStatus exitStatus) {
        setRunning(false);
        if (m_cancelRequested) {
            m_cancelRequested = false;
            setStatus(QStringLiteral("Operation cancelled."));
        } else if (exitStatus == QProcess::NormalExit && code == 0) setStatus(QStringLiteral("Operation completed successfully."));
        else setStatus(QStringLiteral("Operation failed (exit code %1). Check output for details.").arg(code));
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setRunning(false);
            m_cancelRequested = false;
            setStatus(QStringLiteral("Could not start the selected runtime or package manager."));
            appendOutput(m_process.errorString() + QLatin1Char(10));
        }
    });
}

bool UniversalApplicationController::running() const { return m_running; }
QString UniversalApplicationController::status() const { return m_status; }
QString UniversalApplicationController::output() const { return m_output; }
void UniversalApplicationController::setRunning(bool value) { if (m_running == value) return; m_running = value; emit runningChanged(); }
void UniversalApplicationController::setStatus(const QString &value) { if (m_status == value) return; m_status = value; emit statusChanged(); }
void UniversalApplicationController::appendOutput(const QString &value) {
    if (value.isEmpty()) return;
    constexpr qsizetype limit = 60000;
    m_output += value;
    if (m_output.size() > limit) m_output = QStringLiteral("[Earlier output truncated]") + QLatin1Char(10) + m_output.right(limit);
    emit outputChanged();
}

bool UniversalApplicationController::setWinePrefixPath(const QString &path) {
    if (path.trimmed().isEmpty()) {
        m_winePrefixPath.clear();
        return true;
    }
    const QFileInfo rootInfo(path);
    if (!rootInfo.exists() || !rootInfo.isDir() || rootInfo.isSymLink()) {
        setStatus(QStringLiteral("Selected Wine prefix is missing, not a directory, or is a symbolic link."));
        return false;
    }
    const QString canonical = rootInfo.canonicalFilePath();
    const QFileInfo registry(QDir(canonical).filePath(QStringLiteral("system.reg")));
    if (canonical.isEmpty() || canonical == QStringLiteral("/") ||
        !registry.isFile() || registry.isSymLink() || registry.canonicalPath() != canonical) {
        setStatus(QStringLiteral("Selected Wine prefix does not contain a safe Wine registry."));
        return false;
    }
    m_winePrefixPath = canonical;
    setStatus(QStringLiteral("Managed isolated Wine prefix selected for Windows application operations."));
    return true;
}

QVariantMap UniversalApplicationController::inspectFile(const QString &path) const {
    const auto app = wtl::UniversalAppEngine::inspect(path);
    QVariantMap result;
    result.insert(QStringLiteral("valid"), !app.path.isEmpty() && app.format != wtl::ApplicationFormat::Unknown);
    result.insert(QStringLiteral("path"), app.path);
    result.insert(QStringLiteral("name"), app.displayName);
    result.insert(QStringLiteral("format"), wtl::UniversalAppEngine::formatName(app.format));
    if (app.path.isEmpty() || app.format == wtl::ApplicationFormat::Unknown) {
        result.insert(QStringLiteral("launchSupported"), false);
        result.insert(QStringLiteral("installSupported"), false);
        result.insert(QStringLiteral("launchError"), QStringLiteral("File is missing, unsafe, or its format is not recognized."));
        result.insert(QStringLiteral("installError"), QStringLiteral("File is missing, unsafe, or its format is not recognized."));
        return result;
    }
    auto capabilities = wtl::RuntimeCapabilities::detect();
    if (!m_winePrefixPath.isEmpty()) capabilities.winePrefix = m_winePrefixPath;
    const auto launch = wtl::UniversalAppEngine::planLaunch(app, capabilities);
    const auto install = wtl::UniversalAppEngine::planInstall(app, capabilities);
    result.insert(QStringLiteral("launchSupported"), launch.supported);
    result.insert(QStringLiteral("installSupported"), install.supported);
    result.insert(QStringLiteral("launchBackend"), wtl::UniversalAppEngine::backendName(launch.backend));
    result.insert(QStringLiteral("installBackend"), wtl::UniversalAppEngine::backendName(install.backend));
    result.insert(QStringLiteral("launchError"), launch.error);
    result.insert(QStringLiteral("installError"), install.error);
    QStringList dependencies = launch.dependencies + install.dependencies;
    dependencies.removeDuplicates();
    result.insert(QStringLiteral("dependencies"), dependencies);
    return result;
}

bool UniversalApplicationController::execute(const wtl::ApplicationPlan &plan, const QString &operation) {
    if (m_running) { setStatus(QStringLiteral("Another application operation is already running.")); return false; }
    if (!plan.supported) { setStatus(plan.error.isEmpty() ? QStringLiteral("This operation is not supported.") : plan.error); return false; }
    QString program = plan.program;
    if (!QFileInfo(program).isAbsolute()) program = QStandardPaths::findExecutable(program);
    if (program.isEmpty()) { setStatus(QStringLiteral("Required executable was not found on PATH.")); return false; }
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for (auto it = plan.environment.cbegin(); it != plan.environment.cend(); ++it) environment.insert(it.key(), it.value());
    m_cancelRequested = false;
    m_process.setProcessEnvironment(environment);
    m_process.setProgram(program);
    m_process.setArguments(plan.arguments);
    m_output.clear(); emit outputChanged();
    setStatus(operation + QStringLiteral(" started using ") + wtl::UniversalAppEngine::backendName(plan.backend) + QStringLiteral("."));
    setRunning(true);
    m_process.start();
    return true;
}

bool UniversalApplicationController::launchFile(const QString &path) {
    const auto app = wtl::UniversalAppEngine::inspect(path);
    auto capabilities = wtl::RuntimeCapabilities::detect();
    if (!m_winePrefixPath.isEmpty()) capabilities.winePrefix = m_winePrefixPath;
    const auto plan = wtl::UniversalAppEngine::planLaunch(app, capabilities);
    return execute(plan, QStringLiteral("Launch"));
}

bool UniversalApplicationController::installFile(const QString &path) {
    const auto app = wtl::UniversalAppEngine::inspect(path);
    auto capabilities = wtl::RuntimeCapabilities::detect();
    if (!m_winePrefixPath.isEmpty()) capabilities.winePrefix = m_winePrefixPath;
    const auto plan = wtl::UniversalAppEngine::planInstall(app, capabilities);
    return execute(plan, QStringLiteral("Install"));
}

void UniversalApplicationController::cancel() {
    if (!m_running || m_cancelRequested) return;
    m_cancelRequested = true;
    setStatus(QStringLiteral("Requesting the application operation to stop."));
    m_process.terminate();
    QTimer::singleShot(2500, this, [this] {
        if (m_cancelRequested && m_process.state() != QProcess::NotRunning) {
            setStatus(QStringLiteral("The process did not stop gracefully; forcing termination."));
            m_process.kill();
        }
    });
}
