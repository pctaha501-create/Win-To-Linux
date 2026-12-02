#include "universal_app_engine.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>
namespace wtl { namespace {
ApplicationPlan unsupported(const QString&r,const QStringList&d={}){ApplicationPlan p;p.error=r;p.dependencies=d;return p;}
ApplicationPlan command(RuntimeBackend b,const QString&p,const QStringList&a,const QStringList&d={}){if(p.isEmpty())return unsupported("Required runtime executable was not found.",d);ApplicationPlan x;x.backend=b;x.program=p;x.arguments=a;x.dependencies=d;x.supported=true;return x;}
QString exe(const QString&n){return QStandardPaths::findExecutable(n);}
bool magic(const QByteArray&d,const char*m,qsizetype n){return d.size()>=n&&d.left(n)==QByteArray(m,n);}
QString safeFile(const QString&p){QFileInfo i(p);if(!i.exists()||!i.isFile()||i.isSymLink())return {};return i.canonicalFilePath();}
QString safeDirectory(const QString&p){QFileInfo i(p);if(!i.exists()||!i.isDir()||i.isSymLink())return {};QString c=i.canonicalFilePath();return c.isEmpty()||c==QStringLiteral("/")?QString():c;}
QString safeWinePrefix(const QString&p){QString root=safeDirectory(p);if(root.isEmpty())return {};QFileInfo registry(QDir(root).filePath(QStringLiteral("system.reg")));if(!registry.isFile()||registry.isSymLink()||registry.canonicalPath()!=root)return {};return root;}
QString interpreter(const QByteArray&h){QString l=QString::fromUtf8(h).section('\n',0,0).trimmed();if(!l.startsWith("#!"))return {};auto a=l.mid(2).trimmed().split(QRegularExpression(R"(\s+)"),Qt::SkipEmptyParts);if(a.isEmpty())return {};QString n=a.first();if(n.endsWith("/env")&&a.size()>1)n=a.at(1);return n;}
}
RuntimeCapabilities RuntimeCapabilities::detect(){RuntimeCapabilities c;c.aptGet=exe("apt-get");c.dnf=exe("dnf");c.flatpak=exe("flatpak");c.snap=exe("snap");c.wine=exe("wine");c.winePrefix=safeWinePrefix(qEnvironmentVariable("WINEPREFIX"));c.proton=exe("proton");c.protonDataPath=safeDirectory(qEnvironmentVariable("STEAM_COMPAT_DATA_PATH"));c.waydroid=exe("waydroid");c.shell=exe("sh");c.python3=exe("python3");c.java=exe("java");return c;}
ApplicationDescriptor UniversalAppEngine::inspect(const QString&p){ApplicationDescriptor a;a.path=safeFile(p);if(!a.path.isEmpty()){a.format=detectFormat(a.path);a.displayName=QFileInfo(a.path).completeBaseName();}return a;}
ApplicationFormat UniversalAppEngine::detectFormat(const QString&p){
 QString path=safeFile(p);if(path.isEmpty())return ApplicationFormat::Unknown;QFile f(path);if(!f.open(QIODevice::ReadOnly))return ApplicationFormat::Unknown;QByteArray h=f.read(4096);QString s=QFileInfo(path).suffix().toLower();
 if(magic(h,"!<arch>\n",8))return ApplicationFormat::DebianPackage;
 if(magic(h,"\xed\xab\xee\xdb",4))return ApplicationFormat::RpmPackage;
 if(magic(h,"MZ",2))return s=="msi"?ApplicationFormat::WindowsInstaller:ApplicationFormat::WindowsExecutable;
 if(magic(h,"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1",8))return ApplicationFormat::WindowsInstaller;
 if(magic(h,"hsqs",4))return ApplicationFormat::SnapPackage;
 if(magic(h,"PK\x03\x04",4)){if(s=="apk")return ApplicationFormat::AndroidPackage;if(s=="jar")return ApplicationFormat::JavaArchive;}
 if(magic(h,"\x7f""ELF",4)){const QByteArray appImageMagic=h.mid(8,3);if(appImageMagic==QByteArray("AI\x01",3)||appImageMagic==QByteArray("AI\x02",3))return ApplicationFormat::AppImage;return ApplicationFormat::NativeElf;}
 if(s=="flatpak")return ApplicationFormat::FlatpakBundle;
 QString i=interpreter(h);if(i.contains("python")||s=="py")return ApplicationFormat::PythonScript;
 if(i.endsWith("/sh")||i.endsWith("/bash")||i=="sh"||i=="bash"||s=="sh")return ApplicationFormat::ShellScript;
 return ApplicationFormat::Unknown;
}
ApplicationPlan UniversalAppEngine::planLaunch(const ApplicationDescriptor&a,const RuntimeCapabilities&c){
 QString p=safeFile(a.path);if(p.isEmpty())return unsupported("Selected application file does not exist or is unsafe.");QFileInfo i(p);
 switch(a.format){
 case ApplicationFormat::NativeElf:case ApplicationFormat::AppImage:if(!i.isExecutable())return unsupported("Executable permission is missing.");return command(a.format==ApplicationFormat::AppImage?RuntimeBackend::AppImage:RuntimeBackend::Native,p,{});
 case ApplicationFormat::WindowsExecutable:{const QString prefix=safeWinePrefix(c.winePrefix);const QString compatData=safeDirectory(c.protonDataPath);if(!c.wine.isEmpty()&&!prefix.isEmpty()){auto x=command(RuntimeBackend::Wine,c.wine,{p});x.environment.insert("WINEPREFIX",prefix);return x;}if(!c.proton.isEmpty()&&!compatData.isEmpty()){auto x=command(RuntimeBackend::Proton,c.proton,{"run",p});x.environment.insert("STEAM_COMPAT_DATA_PATH",compatData);return x;}return unsupported("A configured isolated Windows runtime is required.",{"Create/select a managed Wine prefix, or configure Proton with an existing compatibility-data directory."});}
 case ApplicationFormat::WindowsInstaller:{const QString prefix=safeWinePrefix(c.winePrefix);if(c.wine.isEmpty()||prefix.isEmpty())return unsupported("Wine and a valid isolated Wine prefix are required for MSI installers.",{"wine","managed Wine prefix"});auto x=command(RuntimeBackend::Wine,c.wine,{"msiexec","/i",p});x.environment.insert("WINEPREFIX",prefix);return x;}
 case ApplicationFormat::AndroidPackage:return unsupported("APK files must be installed before launch.",{"Waydroid"});
 case ApplicationFormat::ShellScript:return c.shell.isEmpty()?unsupported("POSIX shell is required.",{"sh"}):command(RuntimeBackend::Shell,c.shell,{p});
 case ApplicationFormat::PythonScript:return c.python3.isEmpty()?unsupported("Python 3 is required.",{"python3"}):command(RuntimeBackend::Python,c.python3,{p});
 case ApplicationFormat::JavaArchive:return c.java.isEmpty()?unsupported("Java runtime is required.",{"java"}):command(RuntimeBackend::Java,c.java,{"-jar",p});
 default:return unsupported("This format is not directly launchable.");
 }}
ApplicationPlan UniversalAppEngine::planInstall(const ApplicationDescriptor&a,const RuntimeCapabilities&c){
 QString p=safeFile(a.path);if(p.isEmpty())return unsupported("Selected package does not exist or is unsafe.");
 switch(a.format){
 case ApplicationFormat::DebianPackage:return c.aptGet.isEmpty()?unsupported("APT is required.",{"apt-get"}):command(RuntimeBackend::Apt,"pkexec",{c.aptGet,"install","-y",p});
 case ApplicationFormat::RpmPackage:return c.dnf.isEmpty()?unsupported("DNF is required.",{"dnf"}):command(RuntimeBackend::Dnf,"pkexec",{c.dnf,"install","-y",p});
 case ApplicationFormat::FlatpakBundle:return c.flatpak.isEmpty()?unsupported("Flatpak is required.",{"flatpak"}):command(RuntimeBackend::Flatpak,c.flatpak,{"install","--user","--noninteractive",p});
 case ApplicationFormat::SnapPackage:return c.snap.isEmpty()?unsupported("Snap is required.",{"snap"}):command(RuntimeBackend::Snap,"pkexec",{c.snap,"install","--dangerous",p});
 case ApplicationFormat::AndroidPackage:return c.waydroid.isEmpty()?unsupported("Waydroid is required.",{"waydroid"}):command(RuntimeBackend::Waydroid,c.waydroid,{"app","install",p});
 case ApplicationFormat::WindowsExecutable:case ApplicationFormat::WindowsInstaller:return planLaunch(a,c);
 default:return unsupported("No install operation exists for this format.");
 }}
ApplicationPlan UniversalAppEngine::planRemove(ApplicationFormat f,const QString&id,const RuntimeCapabilities&c){
 if(!isSafeApplicationId(id))return unsupported("Invalid application identifier.");
 switch(f){
 case ApplicationFormat::DebianPackage:return c.aptGet.isEmpty()?unsupported("APT is required.",{"apt-get"}):command(RuntimeBackend::Apt,"pkexec",{c.aptGet,"remove","-y",id});
 case ApplicationFormat::RpmPackage:return c.dnf.isEmpty()?unsupported("DNF is required.",{"dnf"}):command(RuntimeBackend::Dnf,"pkexec",{c.dnf,"remove","-y",id});
 case ApplicationFormat::FlatpakBundle:return c.flatpak.isEmpty()?unsupported("Flatpak is required.",{"flatpak"}):command(RuntimeBackend::Flatpak,c.flatpak,{"uninstall","--user","--noninteractive",id});
 case ApplicationFormat::SnapPackage:return c.snap.isEmpty()?unsupported("Snap is required.",{"snap"}):command(RuntimeBackend::Snap,"pkexec",{c.snap,"remove",id});
 default:return unsupported("Removal is not supported for this format.");
 }}
QString UniversalAppEngine::formatName(ApplicationFormat f){switch(f){case ApplicationFormat::NativeElf:return "native-elf";case ApplicationFormat::AppImage:return "appimage";case ApplicationFormat::DebianPackage:return "deb";case ApplicationFormat::RpmPackage:return "rpm";case ApplicationFormat::FlatpakBundle:return "flatpak";case ApplicationFormat::SnapPackage:return "snap";case ApplicationFormat::WindowsExecutable:return "windows-exe";case ApplicationFormat::WindowsInstaller:return "windows-msi";case ApplicationFormat::AndroidPackage:return "android-apk";case ApplicationFormat::ShellScript:return "shell-script";case ApplicationFormat::PythonScript:return "python-script";case ApplicationFormat::JavaArchive:return "java-archive";default:return "unknown";}}
QString UniversalAppEngine::backendName(RuntimeBackend b){switch(b){case RuntimeBackend::Native:return "native";case RuntimeBackend::AppImage:return "appimage";case RuntimeBackend::Apt:return "apt";case RuntimeBackend::Dnf:return "dnf";case RuntimeBackend::Flatpak:return "flatpak";case RuntimeBackend::Snap:return "snap";case RuntimeBackend::Wine:return "wine";case RuntimeBackend::Proton:return "proton";case RuntimeBackend::Waydroid:return "waydroid";case RuntimeBackend::Shell:return "shell";case RuntimeBackend::Python:return "python";case RuntimeBackend::Java:return "java";default:return "unsupported";}}
bool UniversalAppEngine::isSafeApplicationId(const QString&id){static const QRegularExpression re("^[A-Za-z0-9][A-Za-z0-9+_.-]{0,127}$");return re.match(id).hasMatch();}
}
