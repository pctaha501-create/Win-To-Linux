#include "universal_app_engine.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QtGlobal>
namespace wtl { namespace {
ApplicationPlan unsupported(const QString&r,const QStringList&d={}){ApplicationPlan p;p.error=r;p.dependencies=d;return p;}
ApplicationPlan command(RuntimeBackend b,const QString&p,const QStringList&a,const QStringList&d={}){if(p.isEmpty())return unsupported("Required runtime executable was not found.",d);ApplicationPlan x;x.backend=b;x.program=p;x.arguments=a;x.dependencies=d;x.supported=true;return x;}
QString exe(const QString&n){return QStandardPaths::findExecutable(n);}
bool magic(const QByteArray&d,const char*m,qsizetype n){return d.size()>=n&&d.left(n)==QByteArray(m,n);}
QString safeFile(const QString&p){QFileInfo i(p);if(!i.exists()||!i.isFile()||i.isSymLink())return {};return i.canonicalFilePath();}
QString safeDirectory(const QString&p){QFileInfo i(p);if(!i.exists()||!i.isDir()||i.isSymLink())return {};QString c=i.canonicalFilePath();return c.isEmpty()||c==QStringLiteral("/")?QString():c;}
QString safeWinePrefix(const QString&p){QString root=safeDirectory(p);return !root.isEmpty()&&UniversalAppEngine::isValidWinePrefix(root)?root:QString();}

quint16 le16(const QByteArray &b, qsizetype i) { return quint16(quint8(b.at(i))) | (quint16(quint8(b.at(i+1))) << 8); }
quint32 le32(const QByteArray &b, qsizetype i) { return quint32(quint8(b.at(i))) | (quint32(quint8(b.at(i+1))) << 8) | (quint32(quint8(b.at(i+2))) << 16) | (quint32(quint8(b.at(i+3))) << 24); }
bool hasPeHeader(const QString &path) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly) || f.size() < 0x40) return false;
    if (!f.seek(0x3c)) return false; const QByteArray off=f.read(4); if (off.size()!=4) return false;
    const quint32 at=le32(off,0); if (at > quint64(f.size())-4) return false;
    return f.seek(at) && f.read(4)==QByteArray("PE\0\0",4);
}
bool validDebArchive(const QString &path) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly) || f.read(8)!=QByteArray("!<arch>\n",8)) return false;
    bool control=false, data=false;
    for (int n=0;n<3;++n) {
        const QByteArray h=f.read(60); if (h.size()!=60 || h.mid(58,2)!="`\n") return false;
        QString name=QString::fromLatin1(h.left(16)).trimmed(); if (name.endsWith('/')) name.chop(1);
        bool ok=false; const qint64 size=h.mid(48,10).trimmed().toLongLong(&ok);
        if (!ok || size<=0 || size>f.size()-f.pos()) return false;
        if (n==0) { if (name!="debian-binary" || size!=4 || f.read(4)!="2.0\n") return false; }
        else {
            if (n==1) control=name.startsWith("control.tar");
            if (n==2) data=name.startsWith("data.tar");
            if (!f.seek(f.pos()+size)) return false;
        }
        if ((size&1) && !f.seek(f.pos()+1)) return false;
    }
    return control && data;
}
bool zipHasEntry(const QString &path, const QByteArray &wanted) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly) || f.size()<22) return false;
    const qint64 tailSize=qMin<qint64>(f.size(),65557); if (!f.seek(f.size()-tailSize)) return false;
    const QByteArray tail=f.read(tailSize); const int eocd=tail.lastIndexOf(QByteArray::fromHex("504b0506"));
    if (eocd<0 || eocd+22>tail.size()) return false;
    const quint32 cdSize=le32(tail,eocd+12), cdOffset=le32(tail,eocd+16);
    if (cdSize==0xffffffffu || cdOffset==0xffffffffu || cdSize>32*1024*1024u || quint64(cdOffset)+cdSize>quint64(f.size())) return false;
    if (!f.seek(cdOffset)) return false; const QByteArray cd=f.read(cdSize); if (cd.size()!=cdSize) return false;
    qsizetype pos=0;
    while (pos+46<=cd.size() && cd.mid(pos,4)==QByteArray::fromHex("504b0102")) {
        const quint16 nameLen=le16(cd,pos+28), extraLen=le16(cd,pos+30), commentLen=le16(cd,pos+32);
        const qsizetype next=pos+46+nameLen+extraLen+commentLen; if (next>cd.size()) return false;
        if (cd.mid(pos+46,nameLen)==wanted) return true;
        pos=next;
    }
    return false;
}

QString interpreter(const QByteArray&h){QString l=QString::fromUtf8(h).section('\n',0,0).trimmed();if(!l.startsWith("#!"))return {};auto a=l.mid(2).trimmed().split(QRegularExpression(R"(\s+)"),Qt::SkipEmptyParts);if(a.isEmpty())return {};QString n=a.first();if(n.endsWith("/env")&&a.size()>1)n=a.at(1);return n;}
}
RuntimeCapabilities RuntimeCapabilities::detect(){RuntimeCapabilities c;c.aptGet=exe("apt-get");c.dnf=exe("dnf");c.flatpak=exe("flatpak");c.snap=exe("snap");c.pkexec=exe("pkexec");c.wine=exe("wine");c.winePrefix=safeWinePrefix(qEnvironmentVariable("WINEPREFIX"));c.proton=exe("proton");c.protonDataPath=safeDirectory(qEnvironmentVariable("STEAM_COMPAT_DATA_PATH"));c.waydroid=exe("waydroid");c.shell=exe("sh");c.python3=exe("python3");c.java=exe("java");return c;}
bool UniversalAppEngine::isValidWinePrefix(const QString&p){
 const QString root=safeDirectory(p);
 if(root.isEmpty())return false;
 const QFileInfo registry(QDir(root).filePath(QStringLiteral("system.reg")));
 if(registry.isFile()&&!registry.isSymLink()&&registry.canonicalPath()==root)return true;
 const QFileInfo driveC(QDir(root).filePath(QStringLiteral("drive_c")));
 const QFileInfo windowsSystem32(QDir(root).filePath(QStringLiteral("drive_c/windows/system32")));
 const QFileInfo dosdevices(QDir(root).filePath(QStringLiteral("dosdevices")));
 const QFileInfo cDrive(QDir(root).filePath(QStringLiteral("dosdevices/c:")));
 return driveC.isDir()&&!driveC.isSymLink()&&windowsSystem32.isDir()&&!windowsSystem32.isSymLink()&&
        dosdevices.isDir()&&!dosdevices.isSymLink()&&cDrive.isSymLink()&&
        cDrive.canonicalFilePath()==driveC.canonicalFilePath();
}
ApplicationDescriptor UniversalAppEngine::inspect(const QString&p){ApplicationDescriptor a;a.path=safeFile(p);if(!a.path.isEmpty()){a.format=detectFormat(a.path);a.displayName=QFileInfo(a.path).completeBaseName();}return a;}
ApplicationFormat UniversalAppEngine::detectFormat(const QString&p){
 QString path=safeFile(p);if(path.isEmpty())return ApplicationFormat::Unknown;QFile f(path);if(!f.open(QIODevice::ReadOnly))return ApplicationFormat::Unknown;QByteArray h=f.read(4096);QString s=QFileInfo(path).suffix().toLower();
 if(s=="deb" && magic(h,"!<arch>\n",8) && validDebArchive(path))return ApplicationFormat::DebianPackage;
 if(s=="rpm" && f.size()>96 && magic(h,"\xed\xab\xee\xdb",4))return ApplicationFormat::RpmPackage;
 if(magic(h,"MZ",2) && hasPeHeader(path))return ApplicationFormat::WindowsExecutable;
 if(s=="msi" && magic(h,"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1",8))return ApplicationFormat::WindowsInstaller;
 if(s=="snap" && f.size()>96 && magic(h,"hsqs",4))return ApplicationFormat::SnapPackage;
 if(magic(h,"PK\x03\x04",4)){if(s=="apk" && zipHasEntry(path,"AndroidManifest.xml"))return ApplicationFormat::AndroidPackage;if(s=="jar")return ApplicationFormat::JavaArchive;}
 if(magic(h,"\x7f""ELF",4)){const QByteArray appImageMagic=h.mid(8,3);if(appImageMagic==QByteArray("AI\x01",3)||appImageMagic==QByteArray("AI\x02",3))return ApplicationFormat::AppImage;return ApplicationFormat::NativeElf;}
 if(s=="flatpak" && magic(h,"flatpak",7) && f.size()>7)return ApplicationFormat::FlatpakBundle;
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
 case ApplicationFormat::DebianPackage:if(c.aptGet.isEmpty())return unsupported("APT is required.",{"apt-get"});if(c.pkexec.isEmpty())return unsupported("pkexec is required for privileged package installation.",{"pkexec"});return command(RuntimeBackend::Apt,c.pkexec,{c.aptGet,"install","-y",p});
 case ApplicationFormat::RpmPackage:if(c.dnf.isEmpty())return unsupported("DNF is required.",{"dnf"});if(c.pkexec.isEmpty())return unsupported("pkexec is required for privileged package installation.",{"pkexec"});return command(RuntimeBackend::Dnf,c.pkexec,{c.dnf,"install","-y",p});
 case ApplicationFormat::FlatpakBundle:return c.flatpak.isEmpty()?unsupported("Flatpak is required.",{"flatpak"}):command(RuntimeBackend::Flatpak,c.flatpak,{"install","--user","--noninteractive","--bundle",p});
 case ApplicationFormat::SnapPackage:if(c.snap.isEmpty())return unsupported("Snap is required.",{"snap"});if(c.pkexec.isEmpty())return unsupported("pkexec is required for privileged Snap installation.",{"pkexec"});return command(RuntimeBackend::Snap,c.pkexec,{c.snap,"install","--dangerous",p});
 case ApplicationFormat::AndroidPackage:return c.waydroid.isEmpty()?unsupported("Waydroid is required.",{"waydroid"}):command(RuntimeBackend::Waydroid,c.waydroid,{"app","install",p});
 case ApplicationFormat::WindowsExecutable:case ApplicationFormat::WindowsInstaller:return planLaunch(a,c);
 default:return unsupported("No install operation exists for this format.");
 }}
ApplicationPlan UniversalAppEngine::planRemove(ApplicationFormat f,const QString&id,const RuntimeCapabilities&c){
 if(!isSafeApplicationId(id))return unsupported("Invalid application identifier.");
 switch(f){
 case ApplicationFormat::DebianPackage:if(c.aptGet.isEmpty())return unsupported("APT is required.",{"apt-get"});if(c.pkexec.isEmpty())return unsupported("pkexec is required for privileged package removal.",{"pkexec"});return command(RuntimeBackend::Apt,c.pkexec,{c.aptGet,"remove","-y",id});
 case ApplicationFormat::RpmPackage:if(c.dnf.isEmpty())return unsupported("DNF is required.",{"dnf"});if(c.pkexec.isEmpty())return unsupported("pkexec is required for privileged package removal.",{"pkexec"});return command(RuntimeBackend::Dnf,c.pkexec,{c.dnf,"remove","-y",id});
 case ApplicationFormat::FlatpakBundle:return c.flatpak.isEmpty()?unsupported("Flatpak is required.",{"flatpak"}):command(RuntimeBackend::Flatpak,c.flatpak,{"uninstall","--user","--noninteractive",id});
 case ApplicationFormat::SnapPackage:if(c.snap.isEmpty())return unsupported("Snap is required.",{"snap"});if(c.pkexec.isEmpty())return unsupported("pkexec is required for privileged Snap removal.",{"pkexec"});return command(RuntimeBackend::Snap,c.pkexec,{c.snap,"remove",id});
 default:return unsupported("Removal is not supported for this format.");
 }}
QString UniversalAppEngine::formatName(ApplicationFormat f){switch(f){case ApplicationFormat::NativeElf:return "native-elf";case ApplicationFormat::AppImage:return "appimage";case ApplicationFormat::DebianPackage:return "deb";case ApplicationFormat::RpmPackage:return "rpm";case ApplicationFormat::FlatpakBundle:return "flatpak";case ApplicationFormat::SnapPackage:return "snap";case ApplicationFormat::WindowsExecutable:return "windows-exe";case ApplicationFormat::WindowsInstaller:return "windows-msi";case ApplicationFormat::AndroidPackage:return "android-apk";case ApplicationFormat::ShellScript:return "shell-script";case ApplicationFormat::PythonScript:return "python-script";case ApplicationFormat::JavaArchive:return "java-archive";default:return "unknown";}}
QString UniversalAppEngine::backendName(RuntimeBackend b){switch(b){case RuntimeBackend::Native:return "native";case RuntimeBackend::AppImage:return "appimage";case RuntimeBackend::Apt:return "apt";case RuntimeBackend::Dnf:return "dnf";case RuntimeBackend::Flatpak:return "flatpak";case RuntimeBackend::Snap:return "snap";case RuntimeBackend::Wine:return "wine";case RuntimeBackend::Proton:return "proton";case RuntimeBackend::Waydroid:return "waydroid";case RuntimeBackend::Shell:return "shell";case RuntimeBackend::Python:return "python";case RuntimeBackend::Java:return "java";default:return "unsupported";}}
bool UniversalAppEngine::isSafeApplicationId(const QString&id){static const QRegularExpression re("^[A-Za-z0-9][A-Za-z0-9+_.-]{0,127}$");return re.match(id).hasMatch();}
}
