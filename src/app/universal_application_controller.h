#pragma once
#include "universal_app_engine.h"
#include <QObject>
#include <QProcess>
#include <QVariantMap>

class UniversalApplicationController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString output READ output NOTIFY outputChanged)
public:
    explicit UniversalApplicationController(QObject *parent = nullptr);
    bool running() const;
    QString status() const;
    QString output() const;
    Q_INVOKABLE bool setWinePrefixPath(const QString &path);
    Q_INVOKABLE QVariantMap inspectFile(const QString &path) const;
    Q_INVOKABLE bool launchFile(const QString &path);
    Q_INVOKABLE bool installFile(const QString &path);
    Q_INVOKABLE void cancel();
signals:
    void runningChanged();
    void statusChanged();
    void outputChanged();
private:
    QProcess m_process;
    bool m_running = false;
    bool m_cancelRequested = false;
    QString m_status;
    QString m_output;
    QString m_winePrefixPath;
    void setRunning(bool value);
    void setStatus(const QString &value);
    void appendOutput(const QString &value);
    bool execute(const wtl::ApplicationPlan &plan, const QString &operation);
};
