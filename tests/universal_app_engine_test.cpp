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
    const QString deb=temp.filePath("sample.deb"), badDeb=temp.filePath("bad.deb"), rpm=temp.filePath("sample.rpm"), badRpm=temp.filePath("bad.rpm"), exe=temp.filePath("sample.exe"), badExe=temp.filePath("bad.exe"), apk=temp.filePath("sample.apk"), badApk=temp.filePath("bad.apk"), badZipApk=temp.filePath("bad-zip.apk"), py=temp.filePath("sample.py"), sh=temp.filePath("sample.sh"), elf=temp.filePath("sample-elf"), badElf=temp.filePath("bad-elf"), wrongArch=temp.filePath("wrong-arch"), wrongClass=temp.filePath("wrong-class"), missingLoader=temp.filePath("missing-loader"), app1=temp.filePath("type1.AppImage"), app2=temp.filePath("type2.AppImage"), fakeApp=temp.filePath("fake.AppImage"), snap=temp.filePath("sample.snap"), fakeSnap=temp.filePath("fake.img"), msiDoc=temp.filePath("sample.doc"), flatpak=temp.filePath("sample.flatpak"), fakeFlatpak=temp.filePath("fake.flatpak"), jar=temp.filePath("sample.jar");
#if defined(__x86_64__)
    const quint16 hostElfMachine=62;
#elif defined(__i386__)
    const quint16 hostElfMachine=3;
#elif defined(__aarch64__)
    const quint16 hostElfMachine=183;
#elif defined(__arm__)
    const quint16 hostElfMachine=40;
#elif defined(__riscv) && __riscv_xlen == 64
    const quint16 hostElfMachine=243;
#elif defined(__powerpc64__)
    const quint16 hostElfMachine=21;
#elif defined(__s390x__)
    const quint16 hostElfMachine=22;
#else
    const quint16 hostElfMachine=0;
#endif
    auto elfFixture=[&](quint16 machine){QByteArray b(120,0);b.replace(0,4,QByteArray::fromHex("7f454c46"));b[4]=char(2);b[5]=char(1);b[6]=char(1);b[16]=char(2);b[18]=char(machine&255);b[19]=char(machine>>8);b[20]=char(1);b[32]=char(64);b[52]=char(64);b[54]=char(56);b[56]=char(1);b[64]=char(1);b[68]=char(5);b[72]=char(0);b[80]=char(0);b[88]=char(120);b[96]=char(120);b[104]=char(120);b[112]=char(0);return b;};
    auto arMember = [&](const QByteArray &name, const QByteArray &payload) { QByteArray h=name+"/"; h=h.leftJustified(16,' ')+QByteArray("0").leftJustified(12,' ')+QByteArray("0").leftJustified(6,' ')+QByteArray("0").leftJustified(6,' ')+QByteArray("100644").leftJustified(8,' ')+QByteArray::number(payload.size()).leftJustified(10,' ')+"`\n"; return h+payload+(payload.size()%2?QByteArray("\n"):QByteArray()); };
    QByteArray debBytes="!<arch>\n"+arMember("debian-binary","2.0\n")+arMember("control.tar.xz","x")+arMember("data.tar.xz","y");
    check(write(deb,debBytes),"valid DEB ar fixture"); check(write(badDeb,QByteArray("!<arch>\n")+"not a deb archive"),"invalid DEB lookalike fixture");
    auto be32bytes=[](quint32 v){return QByteArray(1,char((v>>24)&255))+QByteArray(1,char((v>>16)&255))+QByteArray(1,char((v>>8)&255))+QByteArray(1,char(v&255));};
    auto rpmHeader=[&](bool mainHeader, bool corruptOffset=false){QByteArray indexes,store;if(mainHeader){store=QByteArray("sample\0",7);indexes=be32bytes(1000)+be32bytes(6)+be32bytes(corruptOffset?0xffffffffu:0u)+be32bytes(1);}return QByteArray::fromHex("8eade8")+QByteArray(1,char(1))+QByteArray(4,char(0))+be32bytes(mainHeader?1u:0u)+be32bytes(quint32(store.size()))+indexes+store;};
    QByteArray rpmLead(96,char(0));rpmLead.replace(0,4,QByteArray::fromHex("edabeedb"));rpmLead[4]=char(3);rpmLead.replace(10,6,"sample");
    QByteArray rpmBytes=rpmLead+rpmHeader(false);while(rpmBytes.size()%8)rpmBytes.append(char(0));rpmBytes+=rpmHeader(true);
    QByteArray badRpmBytes=rpmLead+rpmHeader(false);while(badRpmBytes.size()%8)badRpmBytes.append(char(0));badRpmBytes+=rpmHeader(true,true);
    check(write(rpm,rpmBytes),"valid RPM lead and header fixture");check(write(badRpm,badRpmBytes),"RPM with out-of-range header index fixture");
    auto put16=[](QByteArray &b,qsizetype at,quint16 v){b[at]=char(v&255);b[at+1]=char((v>>8)&255);};
    auto put32=[](QByteArray &b,qsizetype at,quint32 v){for(int n=0;n<4;++n)b[at+n]=char((v>>(8*n))&255);};
    QByteArray pe(0x400,0); pe[0]='M'; pe[1]='Z'; put32(pe,0x3c,0x40); pe.replace(0x40,4,QByteArray("PE\0\0",4));
    const qsizetype coff=0x44, optional=coff+20, section=optional+0xf0;
    put16(pe,coff,0x8664); put16(pe,coff+2,1); put16(pe,coff+16,0xf0); put16(pe,coff+18,0x0022);
    put16(pe,optional,0x20b); put32(pe,optional+56,0x2000); put32(pe,optional+60,0x200);
    put32(pe,section+16,0x200); put32(pe,section+20,0x200);
    QByteArray badPeOptional=pe; put16(badPeOptional,optional,0x999);
    QByteArray badPeSection=pe; put32(badPeSection,section+20,0x3f0);
    QByteArray badPeClass=pe; put16(badPeClass,coff,0x014c);
    QByteArray badPeExecutable=pe; put16(badPeExecutable,coff+18,0x0000);
    check(write(exe,pe),"valid PE32+ image, optional header and section table fixture");
    check(write(badExe,"MZ"+QByteArray(80,'x')),"invalid MZ lookalike fixture");
    const QString badPeOpt=temp.filePath("bad-pe-optional.exe"), badPeRaw=temp.filePath("bad-pe-raw.exe"), badPeMachine=temp.filePath("bad-pe-machine.exe"), badPeFlags=temp.filePath("bad-pe-flags.exe");
    check(write(badPeOpt,badPeOptional),"PE with invalid optional-header magic fixture");
    check(write(badPeRaw,badPeSection),"PE with out-of-file section data fixture");
    check(write(badPeMachine,badPeClass),"PE with machine and optional-header class mismatch fixture");
    check(write(badPeFlags,badPeExecutable),"PE without executable-image characteristic fixture");
    auto le16bytes=[](quint16 v){return QByteArray(1,char(v&255))+QByteArray(1,char((v>>8)&255));};
    auto le32bytes=[](quint32 v){return QByteArray(1,char(v&255))+QByteArray(1,char((v>>8)&255))+QByteArray(1,char((v>>16)&255))+QByteArray(1,char((v>>24)&255));};
    auto zipWithEntry=[&](const QByteArray &name){QByteArray local=QByteArray::fromHex("504b0304")+QByteArray(22,0)+le16bytes(quint16(name.size()))+le16bytes(0)+name;QByteArray central=QByteArray::fromHex("504b0102")+QByteArray(24,0)+le16bytes(quint16(name.size()))+le16bytes(0)+le16bytes(0)+le16bytes(0)+le16bytes(0)+le32bytes(0)+le32bytes(0)+name;QByteArray end=QByteArray::fromHex("504b0506")+le16bytes(0)+le16bytes(0)+le16bytes(1)+le16bytes(1)+le32bytes(quint32(central.size()))+le32bytes(quint32(local.size()))+le16bytes(0);return local+central+end;};
    check(write(apk,zipWithEntry("AndroidManifest.xml")),"APK ZIP with manifest fixture"); check(write(badApk,zipWithEntry("not-an-android-app.txt")),"APK ZIP without manifest fixture"); QByteArray malformedZip=zipWithEntry("AndroidManifest.xml"); const qsizetype centralOffset=30+QByteArray("AndroidManifest.xml").size(); malformedZip.replace(centralOffset+42,4,QByteArray::fromHex("ffffffff")); check(write(badZipApk,malformedZip),"malformed APK central-directory fixture");
    check(write(jar,zipWithEntry("META-INF/MANIFEST.MF")),"JAR ZIP fixture");
    check(write(flatpak,QByteArray("flatpak",7)+QByteArray(256,'f')),"Flatpak bundle magic fixture"); check(write(fakeFlatpak,QByteArray("not-flatpak",11)+QByteArray(256,'f')),"invalid Flatpak lookalike fixture");
    check(write(snap,QByteArray::fromHex("68737173")+QByteArray(128,'s')),"Snap SquashFS fixture"); check(write(fakeSnap,QByteArray::fromHex("68737173")+QByteArray(128,'s')),"generic SquashFS lookalike fixture");
    check(write(msiDoc,QByteArray::fromHex("d0cf11e0a1b11ae1")+QByteArray(128,'d')),"OLE document lookalike fixture");
    check(write(py,QByteArray::fromHex("23212f7573722f62696e2f656e7620707974686f6e330a7072696e7428276f6b27290a")),"Python fixture");
    check(write(sh,QByteArray::fromHex("23212f62696e2f73680a6563686f206f6b0a")),"shell fixture");
    check(write(elf,elfFixture(hostElfMachine),true),"structurally valid host ELF fixture");
    check(write(badElf,QByteArray::fromHex("7f454c46")+QByteArray(20,char(0)),true),"truncated ELF lookalike fixture");
    check(write(wrongArch,elfFixture(hostElfMachine==62?183:62),true),"valid ELF for incompatible CPU architecture fixture");
    QByteArray wrongClassBytes(120,0); wrongClassBytes.replace(0,4,QByteArray::fromHex("7f454c46"));
    wrongClassBytes[4]=char(1); wrongClassBytes[5]=char(1); wrongClassBytes[6]=char(1);
    wrongClassBytes[16]=char(2); wrongClassBytes[18]=char(hostElfMachine&255); wrongClassBytes[19]=char(hostElfMachine>>8); wrongClassBytes[20]=char(1);
    wrongClassBytes[28]=char(52); wrongClassBytes[40]=char(52); wrongClassBytes[42]=char(32); wrongClassBytes[44]=char(1);
    wrongClassBytes[52]=char(1); wrongClassBytes[76]=char(5); wrongClassBytes[68]=char(120); wrongClassBytes[72]=char(120);
    check(write(wrongClass,wrongClassBytes,true),"structurally valid ELF32 with incompatible CPU machine fixture");
    QByteArray missingLoaderBytes=elfFixture(hostElfMachine);
    const QByteArray missingLoaderPath("/noemolaturos-test-missing-ld.so");
    missingLoaderBytes[64]=char(3); missingLoaderBytes[72]=char(120);
    missingLoaderBytes[96]=char(missingLoaderPath.size()+1); missingLoaderBytes[104]=char(missingLoaderPath.size()+1);
    missingLoaderBytes.append(missingLoaderPath); missingLoaderBytes.append(char(0));
    check(write(missingLoader,missingLoaderBytes,true),"ELF with missing PT_INTERP loader fixture");
    QByteArray appImage1=elfFixture(hostElfMachine);appImage1.replace(8,3,QByteArray("AI\x01",3));
    QByteArray appImage2=elfFixture(hostElfMachine);appImage2.replace(8,3,QByteArray("AI\x02",3));
    check(write(app1,appImage1,true),"AppImage type 1 ELF fixture");
    check(write(app2,appImage2,true),"AppImage type 2 ELF fixture");
    check(write(fakeApp,elfFixture(hostElfMachine),true),"plain ELF with AppImage suffix fixture");
    check(UniversalAppEngine::detectFormat(deb)==ApplicationFormat::DebianPackage,"validate DEB ar members");
    check(UniversalAppEngine::detectFormat(badDeb)==ApplicationFormat::Unknown,"reject invalid DEB ar archive");
    check(UniversalAppEngine::detectFormat(rpm)==ApplicationFormat::RpmPackage,"validate RPM lead, signature header and main package header");
    check(UniversalAppEngine::detectFormat(badRpm)==ApplicationFormat::Unknown,"reject RPM with out-of-range header index");
    check(UniversalAppEngine::detectFormat(exe)==ApplicationFormat::WindowsExecutable,"validate PE COFF, PE32+ optional header and section bounds");
    check(UniversalAppEngine::detectFormat(badExe)==ApplicationFormat::Unknown,"reject generic MZ file without PE header");
    check(UniversalAppEngine::detectFormat(badPeOpt)==ApplicationFormat::Unknown,"reject invalid PE optional-header magic");
    check(UniversalAppEngine::detectFormat(badPeRaw)==ApplicationFormat::Unknown,"reject PE section data outside file bounds");
    check(UniversalAppEngine::detectFormat(badPeMachine)==ApplicationFormat::Unknown,"reject PE machine and optional-header class mismatch");
    check(UniversalAppEngine::detectFormat(badPeFlags)==ApplicationFormat::Unknown,"reject PE without executable-image characteristic");
    check(UniversalAppEngine::detectFormat(apk)==ApplicationFormat::AndroidPackage,"validate APK AndroidManifest entry");
    check(UniversalAppEngine::detectFormat(badApk)==ApplicationFormat::Unknown,"reject ZIP APK without AndroidManifest"); check(UniversalAppEngine::detectFormat(badZipApk)==ApplicationFormat::Unknown,"reject APK with invalid local-header offset");
    check(UniversalAppEngine::detectFormat(snap)==ApplicationFormat::SnapPackage,"Snap extension and SquashFS signature");
    check(UniversalAppEngine::detectFormat(fakeSnap)==ApplicationFormat::Unknown,"reject generic SquashFS as Snap");
    check(UniversalAppEngine::detectFormat(flatpak)==ApplicationFormat::FlatpakBundle,"validate Flatpak bundle magic");
    check(UniversalAppEngine::detectFormat(fakeFlatpak)==ApplicationFormat::Unknown,"reject invalid Flatpak magic");
    check(UniversalAppEngine::detectFormat(jar)==ApplicationFormat::JavaArchive,"JAR ZIP signature");
    check(UniversalAppEngine::detectFormat(py)==ApplicationFormat::PythonScript,"Python shebang");
    check(UniversalAppEngine::detectFormat(sh)==ApplicationFormat::ShellScript,"POSIX shell shebang");
    check(UniversalAppEngine::detectFormat(elf)==ApplicationFormat::NativeElf,"validate ELF header and program table");
    check(UniversalAppEngine::detectFormat(badElf)==ApplicationFormat::Unknown,"reject truncated ELF header");
    check(UniversalAppEngine::detectFormat(wrongArch)==ApplicationFormat::NativeElf,"recognize structurally valid foreign-architecture ELF");
    check(UniversalAppEngine::detectFormat(wrongClass)==ApplicationFormat::NativeElf,"recognize structurally valid ELF with mismatched class");
    check(UniversalAppEngine::detectFormat(missingLoader)==ApplicationFormat::NativeElf,"recognize ELF with PT_INTERP loader metadata");
    check(UniversalAppEngine::detectFormat(app1)==ApplicationFormat::AppImage,"AppImage type 1 signature");
    check(UniversalAppEngine::detectFormat(app2)==ApplicationFormat::AppImage,"AppImage type 2 signature");
    check(UniversalAppEngine::detectFormat(fakeApp)==ApplicationFormat::NativeElf,"do not trust AppImage filename extension");
    const QString prefix=temp.filePath("isolated-prefix"); check(QDir().mkpath(prefix),"create isolated Wine prefix fixture"); check(write(QDir(prefix).filePath("system.reg"),"WINE REGISTRY Version 2"),"Wine prefix registry fixture");
    RuntimeCapabilities caps; caps.wine="/usr/bin/wine"; caps.winePrefix=QFileInfo(prefix).canonicalFilePath(); caps.aptGet="/usr/bin/apt-get"; caps.pkexec="/usr/bin/pkexec"; caps.dnf="/usr/bin/dnf"; caps.waydroid="/usr/bin/waydroid"; caps.python3="/usr/bin/python3"; caps.shell="/usr/bin/sh"; caps.flatpak="/usr/bin/flatpak"; caps.snap="/usr/bin/snap"; caps.java="/usr/bin/java";
    const auto windows=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),caps);
    check(windows.supported&&windows.backend==RuntimeBackend::Wine,"Wine selection");
    check(windows.arguments.size()==1&&windows.arguments.first()==QFileInfo(exe).canonicalFilePath(),"argument-safe Windows path");
    check(windows.environment.value("WINEPREFIX")==QFileInfo(prefix).canonicalFilePath(),"Wine launch is bound to isolated prefix");
    RuntimeCapabilities noPrefix=caps; noPrefix.winePrefix.clear();
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),noPrefix).supported,"reject Wine launch without isolated prefix");
    const QString prefixLink=temp.filePath("prefix-symlink"); check(QFile::link(prefix,prefixLink),"create Wine prefix symlink fixture");
    RuntimeCapabilities linkedPrefix=caps; linkedPrefix.winePrefix=prefixLink;
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),linkedPrefix).supported,"reject symlinked Wine prefix");
    const QString structuralPrefix=temp.filePath("structural-prefix");
    check(QDir().mkpath(QDir(structuralPrefix).filePath("drive_c/windows/system32")),"create Wine drive C system32 structure");
    check(QDir().mkpath(QDir(structuralPrefix).filePath("dosdevices")),"create Wine dosdevices structure");
    check(QFile::link(QDir(structuralPrefix).filePath("drive_c"),QDir(structuralPrefix).filePath("dosdevices/c:")),"create Wine C drive link");
    check(UniversalAppEngine::isValidWinePrefix(structuralPrefix),"accept initialized Wine prefix structure without eager registry files");
    RuntimeCapabilities structuralCaps=caps; structuralCaps.winePrefix=QFileInfo(structuralPrefix).canonicalFilePath();
    check(UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe),structuralCaps).supported,"launch through structurally valid Wine prefix");
    const QString outsideDrive=temp.filePath("outside-drive"); check(QDir().mkpath(outsideDrive),"create external drive target");
    const QString cDriveLink=QDir(structuralPrefix).filePath("dosdevices/c:");
    check(QFile::remove(cDriveLink)&&QFile::link(outsideDrive,cDriveLink),"replace C drive link with external target");
    check(!UniversalAppEngine::isValidWinePrefix(structuralPrefix),"reject Wine prefix whose C drive escapes prefix root");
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
    const auto wrongArchPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(wrongArch),caps);
    check(!wrongArchPlan.supported&&wrongArchPlan.error.contains("architecture"),"refuse incompatible ELF CPU architecture");
    const auto wrongClassPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(wrongClass),caps);
    check(!wrongClassPlan.supported&&wrongClassPlan.error.contains("class"),"refuse ELF class that does not match its CPU architecture");
    const auto missingLoaderPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(missingLoader),caps);
    check(!missingLoaderPlan.supported&&missingLoaderPlan.error.contains("loader")&&missingLoaderPlan.dependencies.contains(missingLoaderPath),"report missing ELF PT_INTERP dynamic loader before launch");
    const auto nativePlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(QStringLiteral("/bin/true")),caps);
    check(nativePlan.supported&&nativePlan.backend==RuntimeBackend::Native,"native ELF launch plan");
    check(executePlan(nativePlan),"execute native ELF in disposable process");
    const auto flatpakPlan=UniversalAppEngine::planInstall(UniversalAppEngine::inspect(flatpak),caps);
    check(flatpakPlan.supported&&flatpakPlan.backend==RuntimeBackend::Flatpak,"Flatpak bundle install plan");
    check(flatpakPlan.arguments.size()==5&&flatpakPlan.arguments.at(0)=="install"&&flatpakPlan.arguments.at(3)=="--bundle"&&flatpakPlan.arguments.at(4)==QFileInfo(flatpak).canonicalFilePath(),"Flatpak local bundle uses explicit --bundle mode");
    const auto javaPlan=UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(jar),caps);
    check(javaPlan.supported&&javaPlan.backend==RuntimeBackend::Java&&javaPlan.arguments.first()=="-jar","Java archive launch plan");
    check(!UniversalAppEngine::isSafeApplicationId("../escape"),"reject traversal");
    check(!UniversalAppEngine::isSafeApplicationId("name;touch"),"reject shell metacharacter");
    check(UniversalAppEngine::isSafeApplicationId("org.example.app"),"accept application id");
    const auto debRemove=UniversalAppEngine::planRemove(ApplicationFormat::DebianPackage,"org.example.deb",caps);
    check(debRemove.supported&&debRemove.backend==RuntimeBackend::Apt&&debRemove.program=="/usr/bin/pkexec","APT removal plan");
    check(debRemove.arguments.size()==4&&debRemove.arguments.at(1)=="remove"&&debRemove.arguments.at(3)=="org.example.deb","APT removal arguments");
    const auto rpmRemove=UniversalAppEngine::planRemove(ApplicationFormat::RpmPackage,"org.example.rpm",caps);
    check(rpmRemove.supported&&rpmRemove.backend==RuntimeBackend::Dnf&&rpmRemove.program=="/usr/bin/pkexec","DNF removal plan");
    const auto flatpakRemove=UniversalAppEngine::planRemove(ApplicationFormat::FlatpakBundle,"org.example.flatpak",caps);
    check(flatpakRemove.supported&&flatpakRemove.backend==RuntimeBackend::Flatpak&&flatpakRemove.arguments.first()=="uninstall","Flatpak removal plan");
    const auto snapRemove=UniversalAppEngine::planRemove(ApplicationFormat::SnapPackage,"example-snap",caps);
    check(snapRemove.supported&&snapRemove.backend==RuntimeBackend::Snap&&snapRemove.program=="/usr/bin/pkexec","Snap removal plan");
    check(!UniversalAppEngine::planRemove(ApplicationFormat::FlatpakBundle,"../escape",caps).supported,"reject unsafe removal identifier");
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(temp.filePath("missing")),caps).supported,"reject missing file");
    if(failures) return 1;
    std::cout << "PASS: universal application engine detection and runtime planning" << char(10);
    return 0;
}
