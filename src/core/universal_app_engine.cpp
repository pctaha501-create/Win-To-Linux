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
struct ElfMetadata { quint16 machine=0; quint16 type=0; quint8 elfClass=0; QString interpreterPath; };
quint16 elf16(const QByteArray &b, qsizetype i, bool little) {
    const quint8 a=quint8(b.at(i)), c=quint8(b.at(i+1));
    return little ? quint16(a | (quint16(c)<<8)) : quint16((quint16(a)<<8)|c);
}
quint32 elf32(const QByteArray &b, qsizetype i, bool little) {
    quint32 v=0;
    if(little) for(int n=3;n>=0;--n) v=(v<<8)|quint8(b.at(i+n));
    else for(int n=0;n<4;++n) v=(v<<8)|quint8(b.at(i+n));
    return v;
}
quint64 elf64(const QByteArray &b, qsizetype i, bool little) {
    quint64 v=0;
    if(little) for(int n=7;n>=0;--n) v=(v<<8)|quint8(b.at(i+n));
    else for(int n=0;n<8;++n) v=(v<<8)|quint8(b.at(i+n));
    return v;
}
bool readElfMetadata(const QString &path, ElfMetadata *metadata=nullptr) {
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)||f.size()<16) return false;
    const QByteArray ident=f.read(16);
    if(ident.size()!=16||ident.left(4)!=QByteArray::fromHex("7f454c46")) return false;
    const quint8 elfClass=quint8(ident.at(4)), encoding=quint8(ident.at(5));
    if((elfClass!=1&&elfClass!=2)||(encoding!=1&&encoding!=2)||quint8(ident.at(6))!=1) return false;
    const bool little=encoding==1;
    const qsizetype headerSize=elfClass==1?52:64;
    const qsizetype phMin=elfClass==1?32:56;
    if(f.size()<headerSize||!f.seek(0)) return false;
    const QByteArray h=f.read(headerSize);
    if(h.size()!=headerSize) return false;
    const quint16 type=elf16(h,16,little), machine=elf16(h,18,little);
    if((type!=2&&type!=3)||machine==0||elf32(h,20,little)!=1||elf16(h,elfClass==1?40:52,little)<headerSize) return false;
    const quint64 phoff=elfClass==1?elf32(h,28,little):elf64(h,32,little);
    const quint16 phentsize=elf16(h,elfClass==1?42:54,little), phnum=elf16(h,elfClass==1?44:56,little);
    if(phnum==0||phnum==0xffffu||phnum>4096||phentsize<phMin||
       phoff>quint64(f.size())||quint64(phentsize)*phnum>quint64(f.size())-phoff) return false;
    QString interpreterPath;
    for(quint16 n=0;n<phnum;++n) {
        const quint64 at=phoff+quint64(n)*phentsize;
        if(!f.seek(qint64(at))) return false;
        const QByteArray ph=f.read(phentsize);
        if(ph.size()!=phentsize) return false;
        const quint32 segmentType=elf32(ph,0,little);
        const quint64 offset=elfClass==1?elf32(ph,4,little):elf64(ph,8,little);
        const quint64 fileSize=elfClass==1?elf32(ph,16,little):elf64(ph,32,little);
        const quint64 memorySize=elfClass==1?elf32(ph,20,little):elf64(ph,40,little);
        if(offset>quint64(f.size())||fileSize>quint64(f.size())-offset) return false;
        if(segmentType==1&&memorySize<fileSize) return false;
        if(segmentType==3) {
            if(!interpreterPath.isEmpty()||fileSize<2||fileSize>4096||!f.seek(qint64(offset))) return false;
            const QByteArray interpreter=f.read(qsizetype(fileSize));
            if(interpreter.size()!=qsizetype(fileSize)||interpreter.back()!=char(0)||
               interpreter.indexOf(char(0))!=interpreter.size()-1||interpreter.at(0)!='/') return false;
            interpreterPath=QString::fromLocal8Bit(interpreter.constData(),interpreter.size()-1);
        }
    }
    if(metadata) { metadata->machine=machine; metadata->type=type; metadata->elfClass=elfClass; metadata->interpreterPath=interpreterPath; }
    return true;
}
bool elfClassMatchesMachine(quint16 machine, quint8 elfClass) {
    switch(machine) {
    case 3: case 40: return elfClass==1;
    case 21: case 22: case 62: case 183: case 243: return elfClass==2;
    default: return false;
    }
}
bool elfMachineMatchesHost(quint16 machine) {
#if defined(__x86_64__)
    return machine==62 || machine==3;
#elif defined(__i386__)
    return machine==3;
#elif defined(__aarch64__)
    return machine==183 || machine==40;
#elif defined(__arm__)
    return machine==40;
#elif defined(__riscv) && __riscv_xlen == 64
    return machine==243;
#elif defined(__powerpc64__)
    return machine==21;
#elif defined(__s390x__)
    return machine==22;
#else
    Q_UNUSED(machine);
    return false;
#endif
}
QString safeFile(const QString&p){QFileInfo i(p);if(!i.exists()||!i.isFile()||i.isSymLink())return {};return i.canonicalFilePath();}
QString safeDirectory(const QString&p){QFileInfo i(p);if(!i.exists()||!i.isDir()||i.isSymLink())return {};QString c=i.canonicalFilePath();return c.isEmpty()||c==QStringLiteral("/")?QString():c;}
QString safeWinePrefix(const QString&p){QString root=safeDirectory(p);return !root.isEmpty()&&UniversalAppEngine::isValidWinePrefix(root)?root:QString();}

quint16 le16(const QByteArray &b, qsizetype i) { return quint16(quint8(b.at(i))) | (quint16(quint8(b.at(i+1))) << 8); }
quint32 le32(const QByteArray &b, qsizetype i) { return quint32(quint8(b.at(i))) | (quint32(quint8(b.at(i+1))) << 8) | (quint32(quint8(b.at(i+2))) << 16) | (quint32(quint8(b.at(i+3))) << 24); }
quint32 be32(const QByteArray &b, qsizetype i) { return (quint32(quint8(b.at(i))) << 24) | (quint32(quint8(b.at(i+1))) << 16) | (quint32(quint8(b.at(i+2))) << 8) | quint32(quint8(b.at(i+3))); }
bool readRpmHeader(QFile &f, qint64 offset, qint64 &end, bool requireName) {
    if (offset < 0 || offset > f.size() - 16 || !f.seek(offset)) return false;
    const QByteArray fixed = f.read(16);
    if (fixed.size() != 16 || fixed.left(4) != QByteArray::fromHex("8eade801") || quint8(fixed.at(3)) != 1) return false;
    const quint32 indexCount = be32(fixed, 8), storeSize = be32(fixed, 12);
    if (indexCount > 65536 || storeSize > 64u * 1024u * 1024u) return false;
    const quint64 indexBytes = quint64(indexCount) * 16u;
    const quint64 storeStart = quint64(offset) + 16u + indexBytes;
    const quint64 storeEnd = storeStart + storeSize;
    if (storeEnd > quint64(f.size()) || !f.seek(offset + 16)) return false;
    const QByteArray indexes = f.read(qint64(indexBytes));
    const QByteArray store = f.read(storeSize);
    if (quint64(indexes.size()) != indexBytes || quint64(store.size()) != storeSize) return false;
    bool hasName = false;
    for (quint32 n = 0; n < indexCount; ++n) {
        const qsizetype at = qsizetype(n) * 16;
        const quint32 tag = be32(indexes, at), type = be32(indexes, at + 4);
        const quint32 dataOffset = be32(indexes, at + 8), count = be32(indexes, at + 12);
        if (dataOffset > storeSize) return false;
        quint64 byteCount = 0;
        switch (type) {
        case 0: if (count != 0) return false; break;
        case 1: case 2: case 7: byteCount = count; break;
        case 3: byteCount = quint64(count) * 2u; break;
        case 4: byteCount = quint64(count) * 4u; break;
        case 5: byteCount = quint64(count) * 8u; break;
        case 6: {
            if (count != 1 || dataOffset >= storeSize) return false;
            const qsizetype terminator = store.indexOf(char(0), qsizetype(dataOffset));
            if (terminator < 0 || (tag == 1000 && terminator == qsizetype(dataOffset))) return false;
            if (tag == 1000) hasName = true;
            break;
        }
        case 8: case 9: {
            if (count == 0 || dataOffset >= storeSize || count > storeSize - dataOffset) return false;
            qsizetype cursor = qsizetype(dataOffset);
            for (quint32 item = 0; item < count; ++item) {
                const qsizetype terminator = store.indexOf(char(0), cursor);
                if (terminator < 0) return false;
                cursor = terminator + 1;
            }
            break;
        }
        default: return false;
        }
        if (byteCount > quint64(storeSize - dataOffset)) return false;
    }
    if (requireName && !hasName) return false;
    end = qint64(storeEnd);
    return true;
}
bool validRpmArchive(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() < 96 + 16 + 16) return false;
    const QByteArray lead = f.read(96);
    if (lead.size() != 96 || lead.left(4) != QByteArray::fromHex("edabeedb")) return false;
    const quint8 major = quint8(lead.at(4));
    const quint16 type = (quint16(quint8(lead.at(6))) << 8) | quint16(quint8(lead.at(7)));
    const QByteArray packageName = lead.mid(10, 66);
    const qsizetype nameEnd = packageName.indexOf(char(0));
    if ((major != 3 && major != 4) || type > 1 || nameEnd <= 0) return false;
    qint64 signatureEnd = 0;
    if (!readRpmHeader(f, 96, signatureEnd, false)) return false;
    const qint64 mainOffset = signatureEnd + ((8 - (signatureEnd % 8)) % 8);
    qint64 mainEnd = 0;
    return readRpmHeader(f, mainOffset, mainEnd, true) && mainEnd <= f.size();
}
bool hasPeHeader(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() < 0x40 || !f.seek(0x3c)) return false;
    const QByteArray offsetBytes=f.read(4);
    if (offsetBytes.size()!=4) return false;
    const quint64 peOffset=le32(offsetBytes,0);
    if (peOffset>quint64(f.size()) || quint64(f.size())-peOffset<24 || !f.seek(qint64(peOffset))) return false;
    if (f.read(4)!=QByteArray("PE\0\0",4)) return false;
    const QByteArray coff=f.read(20);
    if (coff.size()!=20) return false;
    const quint16 machine=le16(coff,0), sectionCount=le16(coff,2);
    const quint16 optionalSize=le16(coff,16), characteristics=le16(coff,18);
    if (machine==0 || sectionCount==0 || sectionCount>96 || (characteristics&0x0002u)==0 ||
        (characteristics&0x2000u)!=0 || optionalSize<96 || optionalSize>4096 ||
        quint64(f.pos())+optionalSize>quint64(f.size())) return false;
    const QByteArray optional=f.read(optionalSize);
    if (optional.size()!=optionalSize) return false;
    const quint16 magicValue=le16(optional,0);
    if (magicValue!=0x10bu && magicValue!=0x20bu) return false;
    if ((machine==0x014cu || machine==0x01c0u || machine==0x01c4u) && magicValue!=0x10bu) return false;
    if ((machine==0x8664u || machine==0xaa64u || machine==0x5064u || machine==0x0200u) && magicValue!=0x20bu) return false;
    const quint32 imageSize=le32(optional,56), headersSize=le32(optional,60);
    const quint64 sectionTableEnd=quint64(f.pos())+quint64(sectionCount)*40u;
    if (imageSize==0 || headersSize==0 || sectionTableEnd>quint64(f.size()) || headersSize<sectionTableEnd || headersSize>quint64(f.size())) return false;
    for (quint16 n=0;n<sectionCount;++n) {
        const QByteArray section=f.read(40);
        if (section.size()!=40) return false;
        const quint32 rawSize=le32(section,16), rawOffset=le32(section,20);
        if (rawSize==0) { if (rawOffset!=0) return false; continue; }
        if (rawOffset<headersSize || quint64(rawOffset)>quint64(f.size()) || rawSize>quint64(f.size())-rawOffset) return false;
    }
    return true;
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
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() < 22 || wanted.isEmpty()) return false;
    const qint64 tailSize = qMin<qint64>(f.size(), 65557);
    if (!f.seek(f.size() - tailSize)) return false;
    const QByteArray tail = f.read(tailSize);
    const QByteArray eocdMagic = QByteArray::fromHex("504b0506");
    int eocd = -1;
    for (int candidate = tail.lastIndexOf(eocdMagic); candidate >= 0;
         candidate = tail.lastIndexOf(eocdMagic, candidate - 1)) {
        if (candidate + 22 > tail.size()) continue;
        const quint16 commentLength = le16(tail, candidate + 20);
        if (candidate + 22 + commentLength == tail.size()) { eocd = candidate; break; }
    }
    if (eocd < 0) return false;
    const quint16 diskNumber = le16(tail, eocd + 4);
    const quint16 centralDisk = le16(tail, eocd + 6);
    const quint16 entriesOnDisk = le16(tail, eocd + 8);
    const quint16 totalEntries = le16(tail, eocd + 10);
    const quint32 cdSize = le32(tail, eocd + 12);
    const quint32 cdOffset = le32(tail, eocd + 16);
    const quint64 eocdOffset = quint64(f.size() - tailSize) + quint64(eocd);
    if (diskNumber != 0 || centralDisk != 0 || entriesOnDisk != totalEntries ||
        totalEntries == 0xffffu || cdSize == 0xffffffffu || cdOffset == 0xffffffffu ||
        cdSize > 32u * 1024u * 1024u || quint64(cdOffset) + cdSize != eocdOffset ||
        quint64(cdOffset) + cdSize > quint64(f.size())) return false;
    if (!f.seek(cdOffset)) return false;
    const QByteArray cd = f.read(cdSize);
    if (quint64(cd.size()) != cdSize) return false;
    qsizetype pos = 0;
    bool found = false;
    for (quint32 entry = 0; entry < totalEntries; ++entry) {
        if (pos + 46 > cd.size() || cd.mid(pos, 4) != QByteArray::fromHex("504b0102")) return false;
        const quint16 flags = le16(cd, pos + 8);
        const quint16 method = le16(cd, pos + 10);
        const quint32 compressedSize = le32(cd, pos + 20);
        const quint32 uncompressedSize = le32(cd, pos + 24);
        const quint16 nameLength = le16(cd, pos + 28);
        const quint16 extraLength = le16(cd, pos + 30);
        const quint16 commentLength = le16(cd, pos + 32);
        const quint16 startDisk = le16(cd, pos + 34);
        const quint32 localOffset = le32(cd, pos + 42);
        const quint64 next = quint64(pos) + 46u + nameLength + extraLength + commentLength;
        if (next > quint64(cd.size()) || startDisk != 0 || compressedSize == 0xffffffffu ||
            uncompressedSize == 0xffffffffu || localOffset == 0xffffffffu) return false;
        const QByteArray name = cd.mid(pos + 46, nameLength);
        if (name.isEmpty() || quint64(localOffset) + 30u > cdOffset || !f.seek(localOffset)) return false;
        const QByteArray local = f.read(30);
        if (local.size() != 30 || local.left(4) != QByteArray::fromHex("504b0304") ||
            le16(local, 6) != flags || le16(local, 8) != method) return false;
        const quint16 localNameLength = le16(local, 26);
        const quint16 localExtraLength = le16(local, 28);
        if (localNameLength != nameLength) return false;
        const QByteArray localName = f.read(localNameLength);
        if (localName != name || !f.seek(f.pos() + localExtraLength)) return false;
        if (quint64(f.pos()) + compressedSize > cdOffset) return false;
        if (name == wanted) found = true;
        pos = qsizetype(next);
    }
    return found && pos == cd.size();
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
 if(s=="rpm" && validRpmArchive(path))return ApplicationFormat::RpmPackage;
 if(magic(h,"MZ",2) && hasPeHeader(path))return ApplicationFormat::WindowsExecutable;
 if(s=="msi" && magic(h,"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1",8))return ApplicationFormat::WindowsInstaller;
 if(s=="snap" && f.size()>96 && magic(h,"hsqs",4))return ApplicationFormat::SnapPackage;
 if(magic(h,"PK\x03\x04",4)){if(s=="apk" && zipHasEntry(path,"AndroidManifest.xml"))return ApplicationFormat::AndroidPackage;if(s=="jar")return ApplicationFormat::JavaArchive;}
 if(magic(h,"\x7f""ELF",4)){if(!readElfMetadata(path))return ApplicationFormat::Unknown;const QByteArray appImageMagic=h.mid(8,3);if(appImageMagic==QByteArray("AI\x01",3)||appImageMagic==QByteArray("AI\x02",3))return ApplicationFormat::AppImage;return ApplicationFormat::NativeElf;}
 if(s=="flatpak" && magic(h,"flatpak",7) && f.size()>7)return ApplicationFormat::FlatpakBundle;
 QString i=interpreter(h);if(i.contains("python")||s=="py")return ApplicationFormat::PythonScript;
 if(i.endsWith("/sh")||i.endsWith("/bash")||i=="sh"||i=="bash"||s=="sh")return ApplicationFormat::ShellScript;
 return ApplicationFormat::Unknown;
}
ApplicationPlan UniversalAppEngine::planLaunch(const ApplicationDescriptor&a,const RuntimeCapabilities&c){
 QString p=safeFile(a.path);if(p.isEmpty())return unsupported("Selected application file does not exist or is unsafe.");QFileInfo i(p);
 switch(a.format){
 case ApplicationFormat::NativeElf:case ApplicationFormat::AppImage:{ElfMetadata elf;if(!readElfMetadata(p,&elf))return unsupported("ELF executable header or program table is malformed.");if(!elfMachineMatchesHost(elf.machine)||!elfClassMatchesMachine(elf.machine,elf.elfClass))return unsupported("ELF CPU architecture or class is incompatible with this host.",{"matching CPU architecture or a separately configured compatibility runtime"});if(!elf.interpreterPath.isEmpty()){QFileInfo loader(elf.interpreterPath);if(!loader.exists()||!loader.isFile()||loader.canonicalFilePath().isEmpty())return unsupported("Required ELF dynamic loader is missing.",{elf.interpreterPath});}if(!i.isExecutable())return unsupported("Executable permission is missing.");return command(a.format==ApplicationFormat::AppImage?RuntimeBackend::AppImage:RuntimeBackend::Native,p,{});}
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
