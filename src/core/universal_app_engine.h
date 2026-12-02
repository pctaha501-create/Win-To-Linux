#pragma once
#include <QMap>
#include <QString>
#include <QStringList>
namespace wtl {
enum class ApplicationFormat { Unknown, NativeElf, AppImage, DebianPackage, RpmPackage, FlatpakBundle, SnapPackage, WindowsExecutable, WindowsInstaller, AndroidPackage, ShellScript, PythonScript, JavaArchive };
enum class RuntimeBackend { Unsupported, Native, AppImage, Apt, Dnf, Flatpak, Snap, Wine, Proton, Waydroid, Shell, Python, Java };
struct RuntimeCapabilities { QString aptGet,dnf,flatpak,snap,pkexec,wine,winePrefix,proton,protonDataPath,waydroid,shell,python3,java; static RuntimeCapabilities detect(); };
struct ApplicationDescriptor { ApplicationFormat format=ApplicationFormat::Unknown; QString path,displayName; };
struct ApplicationPlan { RuntimeBackend backend=RuntimeBackend::Unsupported; QString program; QStringList arguments; QMap<QString,QString> environment; QStringList dependencies; bool supported=false; QString error; };
class UniversalAppEngine final {
public:
 static ApplicationDescriptor inspect(const QString&);
 static bool isValidWinePrefix(const QString&);
 static ApplicationFormat detectFormat(const QString&);
 static ApplicationPlan planLaunch(const ApplicationDescriptor&,const RuntimeCapabilities&);
 static ApplicationPlan planInstall(const ApplicationDescriptor&,const RuntimeCapabilities&);
 static ApplicationPlan planRemove(ApplicationFormat,const QString&,const RuntimeCapabilities&);
 static QString formatName(ApplicationFormat);
 static QString backendName(RuntimeBackend);
 static bool isSafeApplicationId(const QString&);
};
}
