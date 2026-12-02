#include "universal_app_engine.h"
#include <QFile>
#include <QCoreApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QFileInfo>
#include <QDir>
#include <QTemporaryDir>
#include <iostream>
using namespace wtl;
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    int failures = 0;
    auto check = [&](bool ok, const char *name) { if (!ok) { std::cerr << "FAIL: " << name << char(10); ++failures; } };
    auto executePlan = [&](const ApplicationPlan &plan) { QProcess process; auto env=QProcessEnvironment::systemEnvironment(); for(auto it=plan.environment.cbegin();it!=plan.environment.cend();++it)env.insert(it.key(),it.value()); process.setProcessEnvironment(env); process.setProgram(plan.program); process.setArguments(plan.arguments); process.start(); return process.waitForStarted(5000) && process.waitForFinished(10000) && process.exitStatus()==QProcess::NormalExit && process.exitCode()==0; };
    auto write = [&](const QString &path, const QByteArray &data, bool executable = false) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) return false;
        file.write(data); file.close();
        if (executable) QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);
        return true;
    };
    const QString deb=temp.filePath("sample.deb"), badDeb=temp.filePath("bad.deb"), rpm=temp.filePath("sample.rpm"), exe=temp.filePath("sample.exe"), badExe=temp.filePath("bad.exe"), apk=temp.filePath("sample.apk"), badApk=temp.filePath("bad.apk"), py=temp.filePath("sample.py"), sh=temp.filePath("sample.sh"), elf=temp.filePath("sample-elf"), app1=temp.filePath("type1.AppImage"), app2=temp.filePath("type2.AppImage"), fakeApp=temp.filePath("fake.AppImage"), snap=temp.filePath("sample.snap"), fakeSnap=temp.filePath("fake.img"), snap=temp.filePath("sample.snap"), msiDoc=temp.filePath("sample.doc"), flatpak=temp.filePath("sample.flatpak"), fakeFlatpak=temp.filePath("fake.flatpak"), jar=temp.filePath("sample.jar");
    auto arMember = [&](const QByteArray &name, const QByteArray &payload) { QByteArray h=name+"/"; h=h.leftJustified(16,' ')+QByteArray("0").leftJustified(12,' ')+QByteArray("0").leftJustified(6,' ')+QByteArray("0").leftJustified(6,' ')+QByteArray("100644").leftJustified(8,' ')+QByteArray::number(payload.size()).leftJustified(10,' ')+"`\n"; return h+payload+(payload.size()%2?QByteArray("\n"):QByteArray()); };
    QByteArray debBytes="!<arch>\n"+arMember("debian-binary","2.0\n")+arMember("control.tar.xz","x")+arMember("data.tar.xz","y");
    check(write(deb,debBytes),"valid DEB ar fixture"); check(write(badDeb,QByteArray("!<arch>\n")+"not a deb archive"),"invalid DEB lookalike fixture");
    check(write(rpm,QByteArray::fromHex("edabeedb")+QByteArray(128,'r')),"RPM fixture");
    QByteArray pe(0x40,0); pe[0]='M'; pe[1]='Z'; pe[0x3c]=0x40; pe += QByteArray("PE\0\0",4)+QByteArray(32,'x');
    check(write(exe,pe),"valid PE fixture"); check(write(badExe,"MZ"+QByteArray(80,'x')),"invalid MZ lookalike fixture");
    auto le16bytes=[](quint16 v){return QByteArray(1,char(v&255))+QByteArray(1,char((v>>8)&255));};
    auto le32bytes=[](quint32 v){return QByteArray(1,char(v&255))+QByteArray(1,char((v>>8)&255))+QByteArray(1,char((v>>16)&255))+QByteArray(1,char((v>>24)&255));};
    auto zipWithEntry=[&](const QByteArray &name){QByteArray local=QByteArray::fromHex("504b0304")+QByteArray(22,0)+le16bytes(quint16(name.size()))+le16bytes(0)+name;QByteArray central=QByteArray::fromHex("504b0102")+QByteArray(24,0)+le16bytes(quint16(name.size()))+le16bytes(0)+le16bytes(0)+le16bytes(0)+le16bytes(0)+le32bytes(0)+le32bytes(0)+name;QByteArray end=QByteArray::fromHex("504b0506")+le16bytes(0)+le16bytes(0)+le16bytes(1)+le16bytes(1)+le32bytes(quint32(central.size()))+le32bytes(quint32(local.size()))+le16bytes(0);return local+central+end;};
    check(write(apk,zipWithEntry("AndroidManifest.xml")),"APK ZIP with manifest fixture"); check(write(badApk,zipWithEntry("not-an-android-app.txt")),"APK ZIP without manifest fixture");
    check(write(jar,zipWithEntry("META-INF/MANIFEST.MF")),"JAR ZIP fixture");
    check(write(flatpak,QByteArray("flatpak",7)+QByteArray(256,'f')),"Flatpak bundle magic fixture"); check(write(fakeFlatpak,QByteArray("not-flatpak",11)+QByteArray(256,'f')),"invalid Flatpak lookalike fixture");
    check(write(snap,QByteArray::fromHex("68737173")+QByteArray(128,'s')),"Snap SquashFS fixture"); check(write(fakeSnap,QByteArray::fromHex("68737173")+QByteArray(128,'s')),"generic SquashFS lookalike fixture");
    check(write(snap,QByteArray::fromHex("68737173")+QByteArray(128,'s')),"Snap SquashFS fixture");
    check(write(msiDoc,QByteArray::fromHex("d0cf11e0a1b11ae1")+QByteArray(128,'d')),"OLE document lookalike fixture");
    check(write(py,QByteArray::fromHex("23212f7573722f62696e2f656e7620707974686f6e330a7072696e7428276f6b27290a")),"Python fixture");
    check(write(sh,QByteArray::fromHex("23212f62696e2f73680a6563686f206f6b0a")),"shell fixture");
    check(write(elf,QByteArray::fromHex("7f454c46")+QByteArray(20,char(0)),true),"ELF fixture");
    check(write(app1,QByteArray::fromHex("7f454c46")+QByteArray(4,char(0))+QByteArray("AI\x01",3)+QByteArray(20,char(0)),true),"AppImage type 1 fixture");
    check(write(app2,QByteArray::fromHex("7f454c46")+QByteArray(4,char(0))+QByteArray("AI\x02",3)+QByteArray(20,char(0)),true),"AppImage type 2 fixture");
    check(write(fakeApp,QByteArray::fromHex("7f454c46")+QByteArray(40,char(0)),true),"plain ELF with AppImage suffix fixture");
    check(UniversalAppEngine::detectFormat(deb)==ApplicationFormat::DebianPackage,"validate DEB ar members");
    check(UniversalAppEngine::detectFormat(badDeb)==ApplicationFormat::Unknown,"reject invalid DEB ar archive");
    check(UniversalAppEngine::detectFormat(rpm)==ApplicationFormat::RpmPackage,"RPM magic and minimum structure size");
    check(UniversalAppEngine::detectFormat(exe)==ApplicationFormat::WindowsExecutable,"validate PE header");
    check(UniversalAppEngine::detectFormat(badExe)==ApplicationFormat::Unknown,"reject generic MZ file without PE header");
    check(UniversalAppEngine::detectFormat(apk)==ApplicationFormat::AndroidPackage,"validate APK AndroidManifest entry");
    check(UniversalAppEngine::detectFormat(badApk)==ApplicationFormat::Unknown,"reject ZIP APK without AndroidManifest");
    check(UniversalAppEngine::detectFormat(snap)==ApplicationFormat::SnapPackage,"Snap extension and SquashFS signature");
    check(UniversalAppEngine::detectFormat(fakeSnap)==ApplicationFormat::Unknown,"reject generic SquashFS as Snap");
    check(UniversalAppEngine::detectFormat(snap)==ApplicationFormat::SnapPackage,"recognize Snap SquashFS package");
    check(UniversalAppEngine::detectFormat(flatpak)==ApplicationFormat::FlatpakBundle,"validate Flatpak bundle magic");
    check(UniversalAppEngine::detectFormat(fakeFlatpak)==ApplicationFormat::Unknown,"reject invalid Flatpak magic");
    check(UniversalAppEngine::detectFormat(jar)==ApplicationFormat::JavaArchive,"JAR ZIP signature");
    check(UniversalAppEngine::detectFormat(py)==ApplicationFormat::PythonScript,"Python shebang");
    check(UniversalAppEngine::detectFormat(sh)==ApplicationFormat::ShellScript,"POSIX shell shebang");
    check(UniversalAppEngine::detectFormat(elf)==ApplicationFormat::NativeElf,"ELF signature");
    check(UniversalAppEngine::detectFormat(app1)==ApplicationFormat::AppImage,"AppImage type 1 signature");
    check(UniversalAppEngine::detectFormat(app2)==ApplicationFormat::AppImage,"AppImage type 2 signature");
    check(UniversalAppEngine::detectFormat(fakeApp)==ApplicationFormat::NativeElf,"do not trust AppImage filename extension");
    const QString prefix=temp.filePath("isolated-prefix"); check(QDir().mkpath(prefix),"create isolated Wine prefix fixture"); check(write(QDir(prefix).filePath("system.reg"),"WINE REGISTRY Version 2"),"Wine prefix registry fixture");
    RuntimeCapabilities caps; caps.wine="/usr/bin/wine"; caps.winePrefix=QFileInfo(prefix).canonicalFilePath(); caps.aptGet="/usr/bin/apt-get"; caps.pkexec="/usr/bin/pkexec"; caps.dnf="/usr/bin/dnf"; caps.waydroid="/usr/bin/waydroid"; caps.python3="/usr/bin/python3"; caps.shell="/usr/bin/sh"; caps.flatpak="/usr/bin/flatpak"; caps.java="/usr/bin/java";
    const auto windows=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),caps);
    check(windows.supported&&windows.backend==RuntimeBackend::Wine,"Wine selection");
    check(windows.arguments.size()==1&&windows.arguments.first()==QFileInfo(exe).canonicalFilePath(),"argument-safe Windows path");
    check(windows.environment.value("WINEPREFIX")==QFileInfo(prefix).canonicalFilePath(),"Wine launch is bound to isolated prefix");
    RuntimeCapabilities noPrefix=caps; noPrefix.winePrefix.clear();
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),noPrefix).supported,"reject Wine launch without isolated prefix");
    const QString prefixLink=temp.filePath("prefix-symlink"); check(QFile::link(prefix,prefixLink),"create Wine prefix symlink fixture");
    RuntimeCapabilities linkedPrefix=caps; linkedPrefix.winePrefix=prefixLink;
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),linkedPrefix).supported,"reject symlinked Wine prefix");
    const QString protonData=temp.filePath("proton-compatdata"); check(QDir().mkpath(protonData),"create Proton compatibility data fixture");
    RuntimeCapabilities protonCaps; protonCaps.proton="/opt/steam/proton"; protonCaps.protonDataPath=QFileInfo(protonData).canonicalFilePath();
    const auto protonPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),protonCaps);
    check(protonPlan.supported&&protonPlan.backend==RuntimeBackend::Proton,"Proton requires configured data path");
    RuntimeCapabilities missingProtonData; missingProtonData.proton="/opt/steam/proton";
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),missingProtonData).supported,"refuse Proton without explicit compatibility data");
    check(protonPlan.environment.value("STEAM_COMPAT_DATA_PATH")==QFileInfo(protonData).canonicalFilePath(),"Proton compatibility data path propagated");
    const QString protonLink=temp.filePath("proton-data-symlink"); check(QFile::link(protonData,protonLink),"create Proton data symlink fixture");
    RuntimeCapabilities linkedProton=protonCaps; linkedProton.protonDataPath=protonLink;
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),linkedProton).supported,"reject symlinked Proton compatibility data");
    const QString msi=temp.filePath("sample.msi"); check(write(msi,QByteArray::fromHex("d0cf11e0a1b11ae1")+QByteArray(128,'m')),"MSI fixture");
    check(UniversalAppEngine::detectFormat(msi)==ApplicationFormat::WindowsInstaller,"MSI extension and compound-file signature");
    check(UniversalAppEngine::detectFormat(msiDoc)==ApplicationFormat::Unknown,"reject generic OLE document as MSI");
    const auto msiPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(msi),caps);
    check(msiPlan.supported&&msiPlan.arguments.size()==3&&msiPlan.arguments.at(0)=="msiexec"&&msiPlan.environment.value("WINEPREFIX")==QFileInfo(prefix).canonicalFilePath(),"MSI uses isolated Wine prefix");
    const auto debPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(deb),caps);
    check(debPlan.supported&&debPlan.backend==RuntimeBackend::Apt&&debPlan.program=="/usr/bin/pkexec","APT install plan");
    check(debPlan.arguments.size()==4&&debPlan.arguments.at(3)==QFileInfo(deb).canonicalFilePath(),"DEB install canonical path");
    RuntimeCapabilities noPkexec=caps; noPkexec.pkexec.clear();
    const auto missingPrivilege=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(deb),noPkexec);
    check(!missingPrivilege.supported&&missingPrivilege.dependencies.contains("pkexec"),"report missing pkexec dependency");
    const auto apkPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(apk),caps);
    check(apkPlan.supported&&apkPlan.backend==RuntimeBackend::Waydroid,"Waydroid APK plan");
    check(apkPlan.arguments.size()==3&&apkPlan.arguments.at(0)=="app"&&apkPlan.arguments.at(1)=="install","Waydroid APK arguments are separated");
    RuntimeCapabilities noWaydroid=caps; noWaydroid.waydroid.clear();
    const auto missingWaydroid=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(apk),noWaydroid);
    check(!missingWaydroid.supported&&missingWaydroid.dependencies.contains("waydroid"),"report missing Waydroid runtime");
    const auto rpmPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(rpm),caps);
    check(rpmPlan.supported&&rpmPlan.backend==RuntimeBackend::Dnf&&rpmPlan.program=="/usr/bin/pkexec","RPM install requires DNF and pkexec");
    const auto snapPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(snap),caps);
    check(snapPlan.supported&&snapPlan.backend==RuntimeBackend::Snap&&snapPlan.program=="/usr/bin/pkexec","Snap install requires pkexec");
    const auto shellPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(sh),caps);
    check(shellPlan.supported&&shellPlan.backend==RuntimeBackend::Shell,"shell launch plan");
    check(executePlan(shellPlan),"execute shell script in disposable process");
    const auto pythonPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(py),caps);
    check(pythonPlan.supported&&pythonPlan.backend==RuntimeBackend::Python,"Python launch plan");
    check(executePlan(pythonPlan),"execute Python script in disposable process");
    const auto nativePlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(QStringLiteral("/bin/true")),caps);
    check(nativePlan.supported&&nativePlan.backend==RuntimeBackend::Native,"native ELF launch plan");
    check(executePlan(nativePlan),"execute native ELF in disposable process");
    const auto flatpakPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(flatpak),caps);
    check(flatpakPlan.supported&&flatpakPlan.backend==RuntimeBackend::Flatpak,"Flatpak bundle install plan");
    const auto javaPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(jar),caps);
    check(javaPlan.supported&&javaPlan.backend==RuntimeBackend::Java&&javaPlan.arguments.first()=="-jar","Java archive launch plan");
    check(!UniversalAppEngine::isSafeApplicationId("../escape"),"reject traversal");
    check(!UniversalAppEngine::isSafeApplicationId("name;touch"),"reject shell metacharacter");
    check(UniversalAppEngine::isSafeApplicationId("org.example.app"),"accept application id");
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(temp.filePath("missing")),caps).supported,"reject missing file");
    if(failures) return 1;
    std::cout << "PASS: universal application engine detection and runtime planning" << char(10);
    return 0;
}
