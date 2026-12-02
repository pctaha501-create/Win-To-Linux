#include "universal_app_engine.h"
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <iostream>
using namespace wtl;
int main() {
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    int failures = 0;
    auto check = [&](bool ok, const char *name) {
        if (!ok) { std::cerr << "FAIL: " << name << '\\n'; ++failures; }
    };
    auto write = [&](const QString &path, const QByteArray &data, bool executable = false) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) return false;
        file.write(data);
        file.close();
        if (executable) QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);
        return true;
    };
    const QString deb = temp.filePath("sample.deb");
    const QString rpm = temp.filePath("sample.rpm");
    const QString exe = temp.filePath("sample.exe");
    const QString apk = temp.filePath("sample.apk");
    const QString py = temp.filePath("sample.py");
    const QString sh = temp.filePath("sample.sh");
    const QString elf = temp.filePath("sample-elf");
    check(write(deb, "!<arch>\\ncontrol"), "DEB fixture");
    check(write(rpm, QByteArray::fromHex("edabeedb") + "payload"), "RPM fixture");
    check(write(exe, "MZ" + QByteArray(20, 'x')), "EXE fixture");
    check(write(apk, "PK\\x03\\x04" + QByteArray(20, 'x')), "APK fixture");
    check(write(py, "#!/usr/bin/env python3\\nprint('ok')\\n"), "Python fixture");
    check(write(sh, "#!/bin/sh\\necho ok\\n"), "shell fixture");
    check(write(elf, QByteArray("\\x7f" "ELF", 4) + QByteArray(20, '\\0'), true), "ELF fixture");
    check(UniversalAppEngine::detectFormat(deb) == ApplicationFormat::DebianPackage, "DEB magic");
    check(UniversalAppEngine::detectFormat(rpm) == ApplicationFormat::RpmPackage, "RPM magic");
    check(UniversalAppEngine::detectFormat(exe) == ApplicationFormat::WindowsExecutable, "EXE magic");
    check(UniversalAppEngine::detectFormat(apk) == ApplicationFormat::AndroidPackage, "APK signature");
    check(UniversalAppEngine::detectFormat(py) == ApplicationFormat::PythonScript, "Python shebang");
    check(UniversalAppEngine::detectFormat(sh) == ApplicationFormat::ShellScript, "POSIX shell shebang");
    check(UniversalAppEngine::detectFormat(elf) == ApplicationFormat::NativeElf, "ELF signature");
    RuntimeCapabilities caps;
    caps.wine = "/usr/bin/wine";
    caps.aptGet = "/usr/bin/apt-get";
    caps.dnf = "/usr/bin/dnf";
    caps.waydroid = "/usr/bin/waydroid";
    caps.python3 = "/usr/bin/python3";
    caps.shell = "/usr/bin/sh";
    const auto windowsPlan = UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(exe), caps);
    check(windowsPlan.supported && windowsPlan.backend == RuntimeBackend::Wine, "Wine selection");
    check(windowsPlan.arguments.size() == 1 && windowsPlan.arguments.first() == QFileInfo(exe).canonicalFilePath(), "argument-safe Windows path");
    const auto debPlan = UniversalAppEngine::planInstall(UniversalAppEngine::inspect(deb), caps);
    check(debPlan.supported && debPlan.backend == RuntimeBackend::Apt && debPlan.program == "pkexec", "APT install plan");
    check(debPlan.arguments.size() == 4 && debPlan.arguments.at(3) == QFileInfo(deb).canonicalFilePath(), "DEB install canonical path");
    const auto apkPlan = UniversalAppEngine::planInstall(UniversalAppEngine::inspect(apk), caps);
    check(apkPlan.supported && apkPlan.backend == RuntimeBackend::Waydroid, "Waydroid APK plan");
    const auto shellPlan = UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(sh), caps);
    check(shellPlan.supported && shellPlan.backend == RuntimeBackend::Shell, "shell launch plan");
    check(!UniversalAppEngine::isSafeApplicationId("../escape"), "reject traversal");
    check(!UniversalAppEngine::isSafeApplicationId("name;touch"), "reject shell metacharacter");
    check(UniversalAppEngine::isSafeApplicationId("org.example.app"), "accept application id");
    check(!UniversalAppEngine::planLaunch(UniversalAppEngine::inspect(temp.filePath("missing")), caps).supported, "reject missing file");
    if (failures) return 1;
    std::cout << "PASS: universal application engine detection and runtime planning\\n";
    return 0;
}
