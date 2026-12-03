#include "system_info.h"
#include "universal_app_engine.h"
#include "distro_detector.h"
#include "desktop_entry_parser.h"
#include "session_backend.h"
#include <QByteArray>
#include <QBuffer>
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QGuiApplication>
#include <QClipboard>
#include <QStringList>
#include <QVariantMap>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStringList>
#include <QStandardPaths>
#include <QSysInfo>
#include <QSet>
#include <algorithm>
#include <unistd.h>
#include <sys/stat.h>
namespace {
QStringList applicationRoots(){
 const QString dataHome=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
 QStringList roots{QDir(dataHome).filePath(QStringLiteral("applications")),QDir(dataHome).filePath(QStringLiteral("flatpak/exports/share/applications"))};
 QStringList dataDirectories=qEnvironmentVariable("XDG_DATA_DIRS").split(QLatin1Char(':'),Qt::SkipEmptyParts);
 if(dataDirectories.isEmpty())dataDirectories={QStringLiteral("/usr/local/share"),QStringLiteral("/usr/share")};
 for(QString directory:dataDirectories){directory=QDir::cleanPath(directory.trimmed());if(directory.isEmpty()||!QDir::isAbsolutePath(directory))continue;roots.append(QDir(directory).filePath(QStringLiteral("applications")));}
 roots.append(QStringLiteral("/var/lib/flatpak/exports/share/applications"));
 roots.append(QStringLiteral("/var/lib/snapd/desktop/applications"));
 roots.removeDuplicates();
 return roots;
}
bool detectQtWaylandPlugin(){
 QStringList roots=QCoreApplication::libraryPaths();roots.append(QLibraryInfo::path(QLibraryInfo::PluginsPath));
 const QStringList names{QStringLiteral("libqwayland-generic.so"),QStringLiteral("libqwayland-egl.so")};
 for(const QString &root:roots){const QDir platforms(QDir(root).filePath(QStringLiteral("platforms")));for(const QString &name:names)if(QFileInfo(platforms.filePath(name)).isFile())return true;}
 return false;
}
}
SystemInfo::SystemInfo(QObject *p):QObject(p){
 auto d=wtl::DistroDetector::detect();m_distribution=d.name.isEmpty()?QStringLiteral("Unknown Linux"):d.name;m_id=d.id.isEmpty()?QStringLiteral("unknown"):d.id;m_family=d.familyName;m_version=d.versionId.isEmpty()?QStringLiteral("Unknown"):d.versionId;m_manager=d.packageManager.isEmpty()?QStringLiteral("Not detected"):d.packageManager;m_managerAvailable=d.packageManagerAvailable;m_kernel=QSysInfo::kernelVersion();m_arch=QSysInfo::currentCpuArchitecture();m_host=QSysInfo::machineHostName();
 QSettings settings;m_lightAppearance=settings.value(QStringLiteral("appearance/light"),false).toBool();m_accentColor=settings.value(QStringLiteral("appearance/accent"),QStringLiteral("#4f7cff")).toString();m_winePath=QStandardPaths::findExecutable(QStringLiteral("wine"));m_bottlesPath=QStandardPaths::findExecutable(QStringLiteral("bottles"));m_qtWaylandPluginAvailable=detectQtWaylandPlugin();discoverNativeTools();discoverSession();refreshApplications();
 m_previewProcess.setProcessChannelMode(QProcess::MergedChannels);
 connect(&m_previewProcess,&QProcess::started,this,[this](){emit previewStateChanged();setStatus(QStringLiteral("Nested preview launcher started. Close the preview window to return to this desktop."));});
 connect(&m_previewProcess,&QProcess::readyReadStandardOutput,this,[this](){m_previewOutput+=QString::fromLocal8Bit(m_previewProcess.readAllStandardOutput());if(m_previewOutput.size()>8192)m_previewOutput=m_previewOutput.right(8192);});
 connect(&m_previewProcess,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int code,QProcess::ExitStatus exitStatus){emit previewStateChanged();if(exitStatus==QProcess::NormalExit&&code==0)setStatus(QStringLiteral("Nested preview closed."));else{QString detail=m_previewOutput.trimmed();if(detail.size()>240)detail=detail.right(240);setStatus(QStringLiteral("Nested preview exited (code %1)%2").arg(code).arg(detail.isEmpty()?QString():QStringLiteral(": ")+detail));}});
 connect(&m_previewProcess,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){if(error==QProcess::FailedToStart)setStatus(QStringLiteral("Could not start nested preview: %1").arg(m_previewProcess.errorString()));emit previewStateChanged();});
}
QString SystemInfo::distribution()const{return m_distribution;} QString SystemInfo::distroId()const{return m_id;} QString SystemInfo::family()const{return m_family;} QString SystemInfo::version()const{return m_version;}
QString SystemInfo::packageManager()const{return m_manager;} bool SystemInfo::managerAvailable()const{return m_managerAvailable;} QString SystemInfo::kernel()const{return m_kernel;} QString SystemInfo::architecture()const{return m_arch;} QString SystemInfo::hostName()const{return m_host;} QVariantList SystemInfo::applications()const{return m_apps;} QVariantList SystemInfo::nativeTools()const{return m_nativeTools;} QString SystemInfo::status()const{return m_status;} bool SystemInfo::previewRunning()const{return m_previewProcess.state()!=QProcess::NotRunning;}
QString SystemInfo::sessionType()const{return m_sessionType;} QString SystemInfo::desktopEnvironment()const{return m_desktopEnvironment;} QString SystemInfo::waylandDisplay()const{return m_waylandDisplay;} QString SystemInfo::xDisplay()const{return m_xDisplay;} QString SystemInfo::runtimeDirectory()const{return m_runtimeDirectory;} QString SystemInfo::runtimeDirectoryStatus()const{return m_runtimeDirectoryStatus;} QVariantList SystemInfo::availableCompositors()const{return m_availableCompositors;} bool SystemInfo::qtWaylandPluginAvailable()const{return m_qtWaylandPluginAvailable;}
QString SystemInfo::previewReadiness()const{
 SessionEnvironment environment;
 environment.runtimeDirectory=m_runtimeDirectory==QStringLiteral("Not set")?QString():m_runtimeDirectory;
 environment.runtimeDirectoryPrivate=m_runtimeDirectory!=QStringLiteral("Not set")&&m_runtimeDirectoryStatus==QStringLiteral("Directory exists and ownership/permissions look safe");
 if(m_waylandDisplay!=QStringLiteral("Not set")&&!m_waylandDisplay.isEmpty()){
  environment.waylandSocketPath=m_waylandDisplay.startsWith(QLatin1Char('/'))?m_waylandDisplay:QDir(m_runtimeDirectory).filePath(m_waylandDisplay);
  struct stat socketInfo{};
  const QByteArray encodedSocket=QFile::encodeName(environment.waylandSocketPath);
  environment.waylandSocketVerified=::lstat(encodedSocket.constData(),&socketInfo)==0&&S_ISSOCK(socketInfo.st_mode)&&socketInfo.st_uid==getuid();
 }
 environment.qtWaylandPluginAvailable=m_qtWaylandPluginAvailable;
 environment.westonAvailable=!QStandardPaths::findExecutable(QStringLiteral("weston")).isEmpty();
 environment.cageAvailable=!QStandardPaths::findExecutable(QStringLiteral("cage")).isEmpty();
 const QString appPath=QCoreApplication::applicationFilePath();
 environment.applicationExecutableVerified=!appPath.isEmpty()&&QFileInfo(appPath).isExecutable();
 const auto backend=createSessionBackend(QStringLiteral("weston-nested"));
 if(!backend)return QStringLiteral("Not ready for nested preview:\n• No supported session backend was selected.");
 return backend->probe(environment).summary;
}
bool SystemInfo::launchNestedPreview(){
 if(previewRunning()){setStatus(QStringLiteral("Nested preview is already running."));return false;}
 const QString readiness=previewReadiness();
 if(readiness.startsWith(QStringLiteral("Not ready"))){setStatus(readiness);return false;}
 const QString appDir=QCoreApplication::applicationDirPath();
 const QStringList candidates{
  QDir(appDir).filePath(QStringLiteral("win-to-linux-isolated-preview")),
  QDir(appDir).filePath(QStringLiteral("../lib/win-to-linux/start-isolated-preview.sh")),
  QDir(appDir).filePath(QStringLiteral("../../../scripts/start-isolated-preview.sh")),
  QStandardPaths::findExecutable(QStringLiteral("win-to-linux-isolated-preview"))
 };
 QString launcher;
 for(const QString &candidate:candidates){if(candidate.isEmpty())continue;const QFileInfo info(candidate);if(info.isFile()&&info.isExecutable()){launcher=info.canonicalFilePath();break;}}
 if(launcher.isEmpty()){setStatus(QStringLiteral("The isolated-preview launcher was not found. Reinstall NoEmolaturOS or build it from the repository."));return false;}
 const QString appPath=QCoreApplication::applicationFilePath();
 if(appPath.isEmpty()||!QFileInfo(appPath).isExecutable()){setStatus(QStringLiteral("The NoEmolaturOS executable path could not be verified."));return false;}
 QProcessEnvironment environment=QProcessEnvironment::systemEnvironment();environment.insert(QStringLiteral("WTL_BIN"),QFileInfo(appPath).canonicalFilePath());
 m_previewOutput.clear();m_previewProcess.setProcessEnvironment(environment);m_previewProcess.setWorkingDirectory(QDir::homePath());m_previewProcess.setProgram(launcher);m_previewProcess.setArguments({});m_previewProcess.start();
 if(!m_previewProcess.waitForStarted(2000)){const QString reason=m_previewProcess.errorString();setStatus(QStringLiteral("Could not start nested preview: %1").arg(reason));emit previewStateChanged();return false;}
 emit previewStateChanged();setStatus(QStringLiteral("Nested preview is starting. Your current desktop and login manager will not be changed."));return true;
}
QString SystemInfo::standaloneReadiness()const{
 SessionEnvironment environment;
#ifdef Q_OS_LINUX
 environment.linuxHost=true;
#endif
 environment.explicitOptIn=qEnvironmentVariable("WTL_ENABLE_DRM_SESSION")==QStringLiteral("1");
 environment.x11DisplaySet=!qEnvironmentVariable("DISPLAY").isEmpty();
 environment.waylandDisplaySet=!qEnvironmentVariable("WAYLAND_DISPLAY").isEmpty();
 const char *terminal=::ttyname(STDIN_FILENO);
 environment.ttyPath=terminal?QString::fromLocal8Bit(terminal):QString();
 environment.realVirtualTerminal=::isatty(STDIN_FILENO)&&environment.ttyPath.startsWith(QStringLiteral("/dev/tty"))&&!environment.ttyPath.startsWith(QStringLiteral("/dev/pts/"));
 const QByteArray runtimeBytes=qgetenv("XDG_RUNTIME_DIR");
 environment.runtimeDirectory=QString::fromLocal8Bit(runtimeBytes);
 struct stat runtimeInfo{};
 environment.runtimeDirectoryPrivate=!runtimeBytes.isEmpty()&&::stat(runtimeBytes.constData(),&runtimeInfo)==0&&S_ISDIR(runtimeInfo.st_mode)&&runtimeInfo.st_uid==getuid()&&(runtimeInfo.st_mode&0077)==0;
 environment.westonAvailable=!QStandardPaths::findExecutable(QStringLiteral("weston")).isEmpty();
 environment.qtWaylandPluginAvailable=m_qtWaylandPluginAvailable;
 const QString appPath=QCoreApplication::applicationFilePath();
 environment.applicationExecutableVerified=!appPath.isEmpty()&&QFileInfo(appPath).isExecutable();
 QDir drmDirectory(QStringLiteral("/dev/dri"));
 const QFileInfoList cards=drmDirectory.entryInfoList(QStringList{QStringLiteral("card*")},QDir::System|QDir::Files|QDir::Readable);
 for(const QFileInfo &card:cards){const QByteArray path=QFile::encodeName(card.absoluteFilePath());if(::access(path.constData(),R_OK|W_OK)==0){environment.drmDeviceAccessible=true;break;}}
 const auto backend=createSessionBackend(QStringLiteral("weston-drm"));
 if(!backend)return QStringLiteral("Not ready for standalone session:\n• No supported session backend was selected.");
 return backend->probe(environment).summary;
}
QString SystemInfo::diagnosticReport()const{
 const QString report=QStringLiteral("NoEmolaturOS diagnostic report\nDistribution: %1 (%2)\nVersion: %3\nFamily: %4\nKernel: %5\nArchitecture: %6\nHost: %7\nDesktop environment: %8\nSession type: %9\nWayland display: %10\nX11 display: %11\nRuntime directory: %12\nRuntime check: %13\nPackage manager: %14\nPackage manager available: %15\nWine available: %16\nBottles available: %17\nDetected compositors: %18")
  .arg(m_distribution).arg(m_id).arg(m_version).arg(m_family).arg(m_kernel).arg(m_arch).arg(m_host).arg(m_desktopEnvironment).arg(m_sessionType)
  .arg(m_waylandDisplay).arg(m_xDisplay).arg(m_runtimeDirectory).arg(m_runtimeDirectoryStatus).arg(m_manager)
  .arg(m_managerAvailable?QStringLiteral("yes"):QStringLiteral("no"))
  .arg(wineAvailable()?QStringLiteral("yes"):QStringLiteral("no"))
  .arg(bottlesAvailable()?QStringLiteral("yes"):QStringLiteral("no"))
  .arg(QString::number(m_availableCompositors.size()));
 QStringList compositorDetails;
 for(const QVariant &entry:m_availableCompositors){const QVariantMap item=entry.toMap();compositorDetails.append(QStringLiteral("%1: %2").arg(item.value(QStringLiteral("name")).toString(),item.value(QStringLiteral("path")).toString()));}
 return report + QStringLiteral("\nQt Wayland platform plugin: %1\nCompositor executables:\n%2\nNested preview readiness:\n%3")
  .arg(m_qtWaylandPluginAvailable?QStringLiteral("available"):QStringLiteral("missing"))
  .arg(compositorDetails.isEmpty()?QStringLiteral("None detected"):compositorDetails.join(QLatin1Char('\n')),previewReadiness());
}
void SystemInfo::copyDiagnosticReport()const{QGuiApplication::clipboard()->setText(diagnosticReport());}
QVariantList SystemInfo::recentNotifications()const{QSettings settings;return settings.value(QStringLiteral("notifications/recent")).toList();}
void SystemInfo::saveRecentNotifications(const QVariantList &notifications){QSettings settings;settings.setValue(QStringLiteral("notifications/recent"),notifications.mid(0,8));}
bool SystemInfo::lightAppearance()const{return m_lightAppearance;}
 QString SystemInfo::accentColor()const{return m_accentColor;}
 void SystemInfo::setAccentColor(const QString &color){static const QStringList allowed={QStringLiteral("#4f7cff"),QStringLiteral("#8b5cf6"),QStringLiteral("#0d9488"),QStringLiteral("#e07836"),QStringLiteral("#d64f75"),QStringLiteral("#64748b")};if(!allowed.contains(color)||m_accentColor==color)return;m_accentColor=color;QSettings settings;settings.setValue(QStringLiteral("appearance/accent"),color);emit appearanceChanged();}
void SystemInfo::setLightAppearance(bool enabled){if(m_lightAppearance==enabled)return;m_lightAppearance=enabled;QSettings settings;settings.setValue(QStringLiteral("appearance/light"),enabled);emit appearanceChanged();}
bool SystemInfo::wineAvailable()const{return !m_winePath.isEmpty();} QString SystemInfo::winePath()const{return m_winePath;} bool SystemInfo::bottlesAvailable()const{return !m_bottlesPath.isEmpty();} QString SystemInfo::bottlesPath()const{return m_bottlesPath;}
void SystemInfo::setStatus(const QString&s){if(m_status==s)return;m_status=s;emit statusChanged();}
void SystemInfo::discoverSession(){
 const QProcessEnvironment env=QProcessEnvironment::systemEnvironment();
 m_sessionType=env.value(QStringLiteral("XDG_SESSION_TYPE")).trimmed().toLower();
 m_waylandDisplay=env.value(QStringLiteral("WAYLAND_DISPLAY")).trimmed();
 m_xDisplay=env.value(QStringLiteral("DISPLAY")).trimmed();
 m_desktopEnvironment=env.value(QStringLiteral("XDG_CURRENT_DESKTOP")).trimmed();
 if(m_desktopEnvironment.isEmpty())m_desktopEnvironment=env.value(QStringLiteral("DESKTOP_SESSION")).trimmed();
 if(m_desktopEnvironment.isEmpty())m_desktopEnvironment=QStringLiteral("Unknown");
 if(m_sessionType.isEmpty()){
  if(!m_waylandDisplay.isEmpty())m_sessionType=QStringLiteral("wayland (inferred)");
  else if(!m_xDisplay.isEmpty())m_sessionType=QStringLiteral("x11 (inferred)");
  else m_sessionType=QStringLiteral("headless/unknown");
 }
 if(m_waylandDisplay.isEmpty())m_waylandDisplay=QStringLiteral("Not set");
 if(m_xDisplay.isEmpty())m_xDisplay=QStringLiteral("Not set");
 m_runtimeDirectory=env.value(QStringLiteral("XDG_RUNTIME_DIR")).trimmed();
 if(m_runtimeDirectory.isEmpty())m_runtimeDirectoryStatus=QStringLiteral("Not set");
 else{
  const QFileInfo runtime(m_runtimeDirectory);
  const QFile::Permissions unsafe=QFile::WriteGroup|QFile::WriteOther;
  const bool ownerMatches=runtime.ownerId()==static_cast<uint>(getuid());
  const bool safePermissions=!(QFile::permissions(m_runtimeDirectory)&unsafe);
  const bool valid=runtime.exists()&&runtime.isDir()&&runtime.isReadable()&&runtime.isWritable()&&ownerMatches&&safePermissions;
  m_runtimeDirectoryStatus=valid?QStringLiteral("Directory exists and ownership/permissions look safe"):QStringLiteral("Invalid or unsafe directory; isolated session startup must not proceed");
 }
 if(m_runtimeDirectory.isEmpty())m_runtimeDirectory=QStringLiteral("Not set");
 const QList<QPair<QString,QString>> candidates={
  {QStringLiteral("Weston"),QStringLiteral("weston")},
  {QStringLiteral("KWin Wayland"),QStringLiteral("kwin_wayland")},
  {QStringLiteral("Sway"),QStringLiteral("sway")},
  {QStringLiteral("Labwc"),QStringLiteral("labwc")},
  {QStringLiteral("Cage"),QStringLiteral("cage")},
  {QStringLiteral("Wayfire"),QStringLiteral("wayfire")},
  {QStringLiteral("River"),QStringLiteral("river")},
  {QStringLiteral("Hyprland"),QStringLiteral("Hyprland")},
  {QStringLiteral("Niri"),QStringLiteral("niri")}
 };
 for(const auto &candidate:candidates){
  const QString path=QStandardPaths::findExecutable(candidate.second);
  if(!path.isEmpty())m_availableCompositors.append(QVariantMap{{QStringLiteral("name"),candidate.first},{QStringLiteral("command"),candidate.second},{QStringLiteral("path"),path}});
 }
}
void SystemInfo::discoverNativeTools(){
 struct Candidate{QString name,command,category;};
 QList<Candidate> candidates={
  {QStringLiteral("Git"),QStringLiteral("git"),QStringLiteral("Development")},
  {QStringLiteral("Curl"),QStringLiteral("curl"),QStringLiteral("Network")},
  {QStringLiteral("Wget"),QStringLiteral("wget"),QStringLiteral("Network")},
  {QStringLiteral("Systemd manager"),QStringLiteral("systemctl"),QStringLiteral("System")},
  {QStringLiteral("Flatpak"),QStringLiteral("flatpak"),QStringLiteral("Applications")},
  {QStringLiteral("Snap"),QStringLiteral("snap"),QStringLiteral("Applications")},
  {QStringLiteral("Podman"),QStringLiteral("podman"),QStringLiteral("Containers")},
  {QStringLiteral("Docker"),QStringLiteral("docker"),QStringLiteral("Containers")},
  {QStringLiteral("Firewall control"),QStringLiteral("nft"),QStringLiteral("Security")}
 };
 if(m_family==QStringLiteral("debian")){
  candidates.append({QStringLiteral("APT"),QStringLiteral("apt-get"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("DPKG"),QStringLiteral("dpkg"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("UFW firewall"),QStringLiteral("ufw"),QStringLiteral("Security")});
 }else if(m_family==QStringLiteral("redhat")){
  candidates.append({QStringLiteral("DNF"),QStringLiteral("dnf"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("RPM"),QStringLiteral("rpm"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("FirewallD"),QStringLiteral("firewall-cmd"),QStringLiteral("Security")});
  candidates.append({QStringLiteral("SELinux tools"),QStringLiteral("semanage"),QStringLiteral("Security")});
 }else if(m_family==QStringLiteral("arch")){
  candidates.append({QStringLiteral("Pacman"),QStringLiteral("pacman"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("Yay helper"),QStringLiteral("yay"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("Paru helper"),QStringLiteral("paru"),QStringLiteral("Packages")});
 }else if(m_family==QStringLiteral("opensuse")){
  candidates.append({QStringLiteral("Zypper"),QStringLiteral("zypper"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("RPM"),QStringLiteral("rpm"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("FirewallD"),QStringLiteral("firewall-cmd"),QStringLiteral("Security")});
 }else if(m_family==QStringLiteral("alpine")){
  candidates.append({QStringLiteral("Alpine Package Manager"),QStringLiteral("apk"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("OpenRC service manager"),QStringLiteral("rc-service"),QStringLiteral("System")});
 }else if(m_family==QStringLiteral("void")){
  candidates.append({QStringLiteral("XBPS package manager"),QStringLiteral("xbps-install"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("XBPS package query"),QStringLiteral("xbps-query"),QStringLiteral("Packages")});
  candidates.append({QStringLiteral("runit service manager"),QStringLiteral("sv"),QStringLiteral("System")});
 }
 if(m_id==QStringLiteral("kali")){
  const QList<Candidate> security={
   {QStringLiteral("Nmap"),QStringLiteral("nmap"),QStringLiteral("Security testing")},
   {QStringLiteral("Metasploit console"),QStringLiteral("msfconsole"),QStringLiteral("Security testing")},
   {QStringLiteral("SQLmap"),QStringLiteral("sqlmap"),QStringLiteral("Security testing")},
   {QStringLiteral("Hydra"),QStringLiteral("hydra"),QStringLiteral("Security testing")},
   {QStringLiteral("Aircrack-ng"),QStringLiteral("aircrack-ng"),QStringLiteral("Wireless security")},
   {QStringLiteral("John the Ripper"),QStringLiteral("john"),QStringLiteral("Password auditing")},
   {QStringLiteral("Nikto"),QStringLiteral("nikto"),QStringLiteral("Web security")},
   {QStringLiteral("Gobuster"),QStringLiteral("gobuster"),QStringLiteral("Web security")},
   {QStringLiteral("Tcpdump"),QStringLiteral("tcpdump"),QStringLiteral("Network analysis")},
   {QStringLiteral("Hashcat"),QStringLiteral("hashcat"),QStringLiteral("Password auditing")}
  };
  candidates.append(security);
 }
 QSet<QString> seen;
 for(const Candidate &candidate:candidates){
  if(seen.contains(candidate.command))continue;seen.insert(candidate.command);
  const QString path=QStandardPaths::findExecutable(candidate.command);
  if(path.isEmpty())continue;
  m_nativeTools.append(QVariantMap{{QStringLiteral("name"),candidate.name},{QStringLiteral("command"),candidate.command},{QStringLiteral("category"),candidate.category},{QStringLiteral("path"),path}});
 }
}
QString SystemInfo::desktopIconData(const QString &desktopFile) const {
 QFile file(desktopFile);
 DesktopEntryInfo entry;
 if (file.open(QIODevice::ReadOnly | QIODevice::Text))
  entry = DesktopEntryParser::parse(QString::fromUtf8(file.readAll()));
 QIcon icon;
 if (!entry.icon.isEmpty()) {
  const QFileInfo iconInfo(entry.icon);
  if (iconInfo.isAbsolute() && iconInfo.isFile()) icon = QIcon(entry.icon);
  else icon = QIcon::fromTheme(entry.icon);
 }
 if (icon.isNull()) icon = QIcon::fromTheme(QStringLiteral("application-x-executable"));
 QImage image(48, 48, QImage::Format_ARGB32_Premultiplied);
 image.fill(Qt::transparent);
 QPainter painter(&image);
 painter.setRenderHint(QPainter::Antialiasing, true);
 if (!icon.isNull()) {
  const QPixmap pixmap = icon.pixmap(QSize(48, 48));
  painter.drawPixmap(QRect(0, 0, 48, 48), pixmap);
 } else {
  const uint hash = qHash(entry.name.isEmpty() ? desktopFile : entry.name);
  const QColor tile = QColor::fromHsv(static_cast<int>(hash % 360U), 155, 205);
  painter.setPen(Qt::NoPen);
  painter.setBrush(tile);
  painter.drawRoundedRect(QRectF(1, 1, 46, 46), 11, 11);
  painter.setPen(Qt::white);
  QFont font = painter.font(); font.setBold(true); font.setPixelSize(25); painter.setFont(font);
  painter.drawText(QRect(0, 0, 48, 48), Qt::AlignCenter,
                   entry.name.isEmpty() ? QStringLiteral("?") : entry.name.left(1).toUpper());
 }
 painter.end();
 QByteArray png;
 QBuffer buffer(&png);
 if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) return {};
 return QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64());
}

void SystemInfo::refreshApplications(){
 const QStringList roots=applicationRoots();
 QSet<QString> seenDesktopIds;QVariantList list;
 for(const QString &root:roots){
  QDirIterator iterator(root,QStringList{QStringLiteral("*.desktop")},QDir::Files|QDir::Readable,QDirIterator::Subdirectories);
  QFileInfoList desktopFiles;
  while(iterator.hasNext())desktopFiles.append(QFileInfo(iterator.next()));
  std::sort(desktopFiles.begin(),desktopFiles.end(),[&root](const QFileInfo &a,const QFileInfo &b){
   const QDir base(root);
   return base.relativeFilePath(a.absoluteFilePath()).toCaseFolded()<base.relativeFilePath(b.absoluteFilePath()).toCaseFolded();
  });
  for(const QFileInfo &fi:desktopFiles){
   QString desktopId=QDir(root).relativeFilePath(fi.absoluteFilePath());desktopId.replace(QLatin1Char('/'),QLatin1Char('-'));
   if(seenDesktopIds.contains(desktopId))continue;
   // XDG application roots are ordered by priority. Even a Hidden=true entry
   // in a higher-priority root must mask the same desktop ID in lower roots.
   seenDesktopIds.insert(desktopId);
   QString path=fi.canonicalFilePath();if(path.isEmpty())path=fi.absoluteFilePath();
   QFile file(fi.absoluteFilePath());if(!file.open(QIODevice::ReadOnly|QIODevice::Text))continue;
   const DesktopEntryInfo entry=DesktopEntryParser::parse(QString::fromUtf8(file.readAll()));
   if(entry.type!=QStringLiteral("Application")||entry.hidden||entry.noDisplay||entry.name.isEmpty()||entry.exec.isEmpty())continue;
   list.append(QVariantMap{{QStringLiteral("name"),entry.name},{QStringLiteral("comment"),entry.comment},{QStringLiteral("desktopFile"),fi.absoluteFilePath()}});
  }
 }
 std::sort(list.begin(),list.end(),[](const QVariant &a,const QVariant &b){
  return a.toMap().value(QStringLiteral("name")).toString().toCaseFolded()<b.toMap().value(QStringLiteral("name")).toString().toCaseFolded();
 });
 if(list.size()>250)list=list.mid(0,250);
 m_apps=list;emit applicationsChanged();setStatus(QStringLiteral("Found %1 desktop entries.").arg(m_apps.size()));
}
bool SystemInfo::launchDesktopFile(const QString &desktopFile){
 QFileInfo fi(desktopFile);const QString path=fi.canonicalFilePath();bool allowed=false;
 const QStringList roots=applicationRoots();
 for(const QString &root:roots){const QString canonicalRoot=QFileInfo(root).canonicalFilePath();if(!canonicalRoot.isEmpty()&&path.startsWith(canonicalRoot+QLatin1Char('/'))){allowed=true;break;}}
 if(path.isEmpty()||!allowed||!QFileInfo(path).isFile()||QFileInfo(path).suffix()!=QStringLiteral("desktop")){setStatus(QStringLiteral("Launch blocked: invalid desktop entry path."));return false;}
 QFile file(path);if(!file.open(QIODevice::ReadOnly|QIODevice::Text)){setStatus(QStringLiteral("Could not read desktop entry."));return false;}
 const DesktopEntryInfo entry=DesktopEntryParser::parse(QString::fromUtf8(file.readAll()));
 if(entry.type!=QStringLiteral("Application")||entry.hidden||entry.noDisplay||entry.terminal||entry.exec.isEmpty()){setStatus(QStringLiteral("Entry is not a launchable Application, is hidden/terminal-based, or has no launch command."));return false;}
 if(!entry.tryExec.isEmpty()){
  QString tryExecutable=entry.tryExec;
  const QString resolvedTry=QFileInfo(tryExecutable).isAbsolute()?(QFileInfo(tryExecutable).isExecutable()?tryExecutable:QString()):QStandardPaths::findExecutable(tryExecutable);
  if(resolvedTry.isEmpty()){setStatus(QStringLiteral("Application is unavailable: TryExec executable '%1' was not found.").arg(entry.tryExec));return false;}
 }
 QString workingDirectory=QDir::homePath();
 if(!entry.workingDirectory.isEmpty()){
  const QFileInfo workInfo(entry.workingDirectory);
  if(workInfo.isDir()&&workInfo.isReadable())workingDirectory=workInfo.canonicalFilePath();
  else {setStatus(QStringLiteral("Application working directory is unavailable."));return false;}
 }
 QString program;QStringList args;QString parseError;
 if(!DesktopEntryParser::splitExec(entry.exec,&program,&args,&parseError,entry.name,entry.icon,path)){setStatus(parseError);return false;}
 if(QFileInfo(program).isAbsolute()){
  if(!QFileInfo(program).isExecutable()){setStatus(QStringLiteral("Executable is not available."));return false;}
 }else{
  const QString resolved=QStandardPaths::findExecutable(program);
  if(resolved.isEmpty()){setStatus(QStringLiteral("Executable not found: %1").arg(program));return false;}
  program=resolved;
 }
 if(QProcess::startDetached(program,args,workingDirectory)){setStatus(QStringLiteral("Started %1.").arg(QFileInfo(program).fileName()));return true;}
 setStatus(QStringLiteral("Failed to start application."));return false;
}
bool SystemInfo::launchTerminal(){
 const QStringList candidates{QStringLiteral("x-terminal-emulator"),QStringLiteral("kgx"),QStringLiteral("gnome-terminal"),QStringLiteral("konsole"),QStringLiteral("xfce4-terminal"),QStringLiteral("mate-terminal"),QStringLiteral("tilix"),QStringLiteral("terminator"),QStringLiteral("kitty"),QStringLiteral("alacritty"),QStringLiteral("foot"),QStringLiteral("wezterm"),QStringLiteral("xterm")};
 QString executable;
 for(const QString &candidate:candidates){executable=QStandardPaths::findExecutable(candidate);if(!executable.isEmpty())break;}
 if(executable.isEmpty()){setStatus(QStringLiteral("No terminal emulator was found on PATH. Install a terminal for your desktop environment; NoEmolaturOS will not install one automatically."));return false;}
 if(!QProcess::startDetached(executable,{},QDir::homePath())){setStatus(QStringLiteral("Could not start terminal emulator: %1").arg(executable));return false;}
 setStatus(QStringLiteral("Launching terminal: %1").arg(QFileInfo(executable).fileName()));return true;
}

bool SystemInfo::launchWindowsFile(const QString&selectedPath){
 if(m_winePath.isEmpty()){setStatus(QStringLiteral("Wine was not found. NoEmolaturOS will not install it automatically."));return false;}
 const auto application=wtl::UniversalAppEngine::inspect(selectedPath);
 if(application.format!=wtl::ApplicationFormat::WindowsExecutable&&application.format!=wtl::ApplicationFormat::WindowsInstaller){
  setStatus(QStringLiteral("Choose a valid Windows PE executable or MSI package; unsafe links and invalid files are rejected."));return false;
 }
 auto capabilities=wtl::RuntimeCapabilities::detect();
 capabilities.wine=m_winePath;
 if(qEnvironmentVariable("WINEPREFIX").isEmpty())capabilities.winePrefix=QDir::home().filePath(QStringLiteral(".wine"));
 const auto plan=wtl::UniversalAppEngine::planLaunch(application,capabilities);
 if(!plan.supported){setStatus(plan.error);return false;}
 QProcess launcher;
 QProcessEnvironment environment=QProcessEnvironment::systemEnvironment();
 for(auto it=plan.environment.cbegin();it!=plan.environment.cend();++it)environment.insert(it.key(),it.value());
 launcher.setProcessEnvironment(environment);
 launcher.setProgram(plan.program);
 launcher.setArguments(plan.arguments);
 launcher.setWorkingDirectory(QDir::homePath());
 if(launcher.startDetached()){setStatus(QStringLiteral("Started Windows file through the Universal App Engine and isolated Wine prefix. Compatibility is not guaranteed."));return true;}
 setStatus(QStringLiteral("Wine could not start the selected file: %1").arg(launcher.errorString()));return false;
}
