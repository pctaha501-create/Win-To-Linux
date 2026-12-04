#include "browser_adapters.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QCoreApplication>
int main(int argc,char**argv){QGuiApplication app(argc,argv);QCoreApplication::setApplicationName("NoEmolaturOS");QCoreApplication::setApplicationVersion(WTL_VERSION);SystemInfo system;ProcessMonitor processMonitor;PackageOperationController packageOperations;FileManager fileManager;WinePrefixController winePrefixController;QQmlApplicationEngine engine;auto*x=engine.rootContext();x->setContextProperty("systemInfo",&system);x->setContextProperty("processMonitor",&processMonitor);x->setContextProperty("packageOperations",&packageOperations);x->setContextProperty("fileManager",&fileManager);x->setContextProperty("winePrefixController",&winePrefixController);QObject::connect(&engine,&QQmlApplicationEngine::objectCreationFailed,&app,[](){QCoreApplication::exit(1);},Qt::QueuedConnection);engine.load(QUrl("qrc:/qml/Main.qml"));if(engine.rootObjects().isEmpty())return 1;return app.exec();}
