#include "universal_app_engine.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTemporaryDir>
#include <iostream>
using namespace wtl;
int main() {
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    int failures = 0;
    auto check = [&](bool ok, const char *name) { if (!ok) { std::cerr << "FAIL: " << name << char(10); ++failures; } };
    auto write = [&](const QString &path, const QByteArray &data, bool executable = false) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) return false;
        file.write(data); file.close();
        if (executable) QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);
        return true;
    };
    const QString deb=temp.filePath("sample.deb"), rpm=temp.filePath("sample.rpm"), exe=temp.filePath("sample.exe"), apk=temp.filePath("sample.apk"), py=temp.filePath("sample.py"), sh=temp.filePath("sample.sh"), elf=temp.filePath("sample-elf"), app1=temp.filePath("type1.AppImage"), app2=temp.filePath("type2.AppImage"), fakeApp=temp.filePath("fake.AppImage");
    check(write(deb,QByteArray::fromHex("213c617263683e0a636f6e74726f6c")),"DEB fixture");
    check(write(rpm,QByteArray::fromHex("edabeedb")+"payload"),"RPM fixture");
    check(write(exe,"MZ"+QByteArray(20,'x')),"EXE fixture");
    check(write(apk,QByteArray::fromHex("504b0304")+QByteArray(20,'x')),"APK fixture");
    check(write(py,QByteArray::fromHex("23212f7573722f62696e2f656e7620707974686f6e330a7072696e7428276f6b27290a")),"Python fixture");
    check(write(sh,QByteArray::fromHex("23212f62696e2f73680a6563686f206f6b0a")),"shell fixture");
    check(write(elf,QByteArray::fromHex("7f454c46")+QByteArray(20,char(0)),true),"ELF fixture");
    check(write(app1,QByteArray::fromHex("7f454c46")+QByteArray(4,char(0))+QByteArray("AI\x01",3)+QByteArray(20,char(0)),true),"AppImage type 1 fixture");
    check(write(app2,QByteArray::fromHex("7f454c46")+QByteArray(4,char(0))+QByteArray("AI\x02",3)+QByteArray(20,char(0)),true),"AppImage type 2 fixture");
    check(write(fakeApp,QByteArray::fromHex("7f454c46")+QByteArray(40,char(0)),true),"plain ELF with AppImage suffix fixture");
    check(UniversalAppEngine::detectFormat(deb)==ApplicationFormat::DebianPackage,"DEB magic");
    check(UniversalAppEngine::detectFormat(rpm)==ApplicationFormat::RpmPackage,"RPM magic");
    check(UniversalAppEngine::detectFormat(exe)==ApplicationFormat::WindowsExecutable,"EXE magic");
    check(UniversalAppEngine::detectFormat(apk)==ApplicationFormat::AndroidPackage,"APK signature");
    check(UniversalAppEngine::detectFormat(py)==ApplicationFormat::PythonScript,"Python shebang");
    check(UniversalAppEngine::detectFormat(sh)==ApplicationFormat::ShellScript,"POSIX shell shebang");
    check(UniversalAppEngine::detectFormat(elf)==ApplicationFormat::NativeElf,"ELF signature");
    check(UniversalAppEngine::detectFormat(app1)==ApplicationFormat::AppImage,"AppImage type 1 signature");
    check(UniversalAppEngine::detectFormat(app2)==ApplicationFormat::AppImage,"AppImage type 2 signature");
    check(UniversalAppEngine::detectFormat(fakeApp)==ApplicationFormat::NativeElf,"do not trust AppImage filename extension");
    const QString prefix=temp.filePath("isolated-prefix"); check(QDir().mkpath(prefix),"create isolated Wine prefix fixture"); check(write(QDir(prefix).filePath("system.reg"),"WINE REGISTRY Version 2"),"Wine prefix registry fixture");
    RuntimeCapabilities caps; caps.wine="/usr/bin/wine"; caps.winePrefix=QFileInfo(prefix).canonicalFilePath(); caps.aptGet="/usr/bin/apt-get"; caps.dnf="/usr/bin/dnf"; caps.waydroid="/usr/bin/waydroid"; caps.python3="/usr/bin/python3"; caps.shell="/usr/bin/sh";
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
    check(protonPlan.environment.value("STEAM_COMPAT_DATA_PATH")==QFileInfo(protonData).canonicalFilePath(),"Proton compatibility data path propagated");
    const QString protonLink=temp.filePath("proton-data-symlink"); check(QFile::link(protonData,protonLink),"create Proton data symlink fixture");
    RuntimeCapabilities linkedProton=protonCaps; linkedProton.protonDataPath=protonLink;
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),linkedProton).supported,"reject symlinked Proton compatibility data");
    const QString msi=temp.filePath("sample.msi"); check(write(msi,QByteArray::fromHex("d0cf11e0a1b11ae1")+QByteArray(32,'x')),"MSI fixture");
    check(UniversalAppEngine::detectFormat(msi)==ApplicationFormat::WindowsInstaller,"MSI compound-file signature");
    const auto msiPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(msi),caps);
    check(msiPlan.supported&&msiPlan.arguments.size()==3&&msiPlan.arguments.at(0)=="msiexec"&&msiPlan.environment.value("WINEPREFIX")==QFileInfo(prefix).canonicalFilePath(),"MSI uses isolated Wine prefix");
    const auto debPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(deb),caps);
    check(debPlan.supported&&debPlan.backend==RuntimeBackend::Apt&&debPlan.program=="pkexec","APT install plan");
    check(debPlan.arguments.size()==4&&debPlan.arguments.at(3)==QFileInfo(deb).canonicalFilePath(),"DEB install canonical path");
    const auto apkPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(apk),caps);
    check(apkPlan.supported&&apkPlan.backend==RuntimeBackend::Waydroid,"Waydroid APK plan");
    const auto shellPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(sh),caps);
    check(shellPlan.supported&&shellPlan.backend==RuntimeBackend::Shell,"shell launch plan");
    check(!UniversalAppEngine::isSafeApplicationId("../escape"),"reject traversal");
    check(!UniversalAppEngine::isSafeApplicationId("name;touch"),"reject shell metacharacter");
    check(UniversalAppEngine::isSafeApplicationId("org.example.app"),"accept application id");
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(temp.filePath("missing")),caps).supported,"reject missing file");
    if(failures) return 1;
    std::cout << "PASS: universal application engine detection and runtime planning" << char(10);
    return 0;
}
