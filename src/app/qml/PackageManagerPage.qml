import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
Item {
 id: root
 property var controller
 property var appEngine
 property string winePrefixPath: ""
 property string selectedApplicationPath: ""
 property var applicationInfo: ({})
 property string pendingFileAction: ""
 property bool lightAppearance: systemInfo.lightAppearance
 readonly property color fg: lightAppearance ? "#1a2432" : "#f4f6fb"
 readonly property color muted: lightAppearance ? "#647084" : "#aab4c4"
 readonly property color panel: lightAppearance ? "#ffffff" : "#10141b"
 readonly property color borderColor: lightAppearance ? "#dce2eb" : "#2b3340"
 property string pendingAction: ""
 property string pendingPackage: ""
 Component.onCompleted: if (appEngine) appEngine.setWinePrefixPath(winePrefixPath)
 onWinePrefixPathChanged: {
  if (appEngine) appEngine.setWinePrefixPath(winePrefixPath)
  if (appEngine && selectedApplicationPath.length > 0)
   applicationInfo = appEngine.inspectFile(selectedApplicationPath)
 }
 FileDialog {
  id: applicationFileDialog
  title: "Select an application or package file"
  fileMode: FileDialog.OpenFile
  nameFilters: ["Supported applications (*.deb *.rpm *.flatpak *.snap *.AppImage *.exe *.msi *.apk *.sh *.py *.jar)", "All files (*)"]
  onAccepted: {
   root.selectedApplicationPath = selectedFile.toLocalFile()
   root.applicationInfo = root.appEngine.inspectFile(root.selectedApplicationPath)
  }
 }
 Dialog {
  id: applicationActionDialog
  modal: true
  title: root.pendingFileAction === "install" ? "Install selected application?" : "Launch selected application?"
  standardButtons: Dialog.Ok | Dialog.Cancel
  anchors.centerIn: parent
  contentItem: Label {
   width: 360; wrapMode: Text.WordWrap; color: root.fg
   text: (root.pendingFileAction === "install" ? "Install " : "Launch ") + root.applicationInfo.name + " (" + root.applicationInfo.format + ")?\n\nOnly continue if you trust this file. Package installation may request administrator authentication."
  }
  onAccepted: {
   if (root.pendingFileAction === "install") root.appEngine.installFile(root.selectedApplicationPath)
   else root.appEngine.launchFile(root.selectedApplicationPath)
   root.pendingFileAction = ""
  }
  onRejected: root.pendingFileAction = ""
 }
 Dialog {
  id: confirmDialog; width: 420; modal: true; title: "Confirm package operation"
  standardButtons: Dialog.Ok | Dialog.Cancel; anchors.centerIn: parent
  contentItem: Label {
   width: 360; wrapMode: Text.WordWrap
   text: "You are about to " + root.pendingAction + " package \"" + root.pendingPackage + "\" on this Linux system. This can modify installed software. Continue only if you intend this change."
   color: root.fg
  }
  onAccepted: {
   if (root.pendingAction === "install") root.controller.installPackage(root.pendingPackage)
   else if (root.pendingAction === "remove") root.controller.removePackage(root.pendingPackage)
  }
 }
 ColumnLayout {
  anchors.fill: parent; spacing: 12
  Label { text: "Package operations"; color: root.fg; font.pixelSize: 19; font.bold: true }
  Label { text: "Manager: " + systemInfo.packageManager + (systemInfo.managerAvailable ? " · detected" : " · unavailable"); color: root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true }
  RowLayout {
   Layout.fillWidth: true; spacing: 8
   TextField { id: packageName; Layout.fillWidth: true; placeholderText: "Package name (e.g. curl)"; enabled: !root.controller.running }
   Button { text: "Check updates"; enabled: !root.controller.running; onClicked: root.controller.checkUpdates() }
  }
  RowLayout {
   Layout.fillWidth: true; spacing: 8
   Button { text: "Install"; enabled: !root.controller.running && packageName.text.trim().length > 0; onClicked: { root.pendingAction="install"; root.pendingPackage=packageName.text.trim(); confirmDialog.open() } }
   Button { text: "Remove"; enabled: !root.controller.running && packageName.text.trim().length > 0; onClicked: { root.pendingAction="remove"; root.pendingPackage=packageName.text.trim(); confirmDialog.open() } }
   Item { Layout.fillWidth: true }
   Button { text: "Cancel operation"; visible: root.controller.running; onClicked: root.controller.cancel() }
  }
  Rectangle {
   Layout.fillWidth: true; Layout.preferredHeight: 245; radius: 10
   color: root.panel; border.color: root.borderColor
   ColumnLayout {
    anchors.fill: parent; anchors.margins: 12; spacing: 7
    Label { text: "Universal application engine"; color: root.fg; font.bold: true; font.pixelSize: 15 }
    Label { text: "Inspect and launch supported files or install local packages with an explicit confirmation."; color: root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true; font.pixelSize: 11 }
    RowLayout {
     Layout.fillWidth: true
     Button { text: "Choose file…"; enabled: !root.appEngine.running; onClicked: applicationFileDialog.open() }
     Label { text: root.applicationInfo.valid ? root.applicationInfo.format : "No file selected"; color: root.fg; elide: Text.ElideMiddle; Layout.fillWidth: true }
    }
    Label { text: root.applicationInfo.valid ? root.selectedApplicationPath : "Select a DEB, RPM, Flatpak, Snap, AppImage, EXE, MSI, APK, shell, Python or JAR file."; color: root.muted; elide: Text.ElideMiddle; Layout.fillWidth: true; font.pixelSize: 10 }
    RowLayout {
     Layout.fillWidth: true
     Button { text: "Launch"; enabled: root.applicationInfo.valid && root.applicationInfo.launchSupported && !root.appEngine.running; onClicked: { root.pendingFileAction = "launch"; applicationActionDialog.open() } }
     Button { text: root.applicationInfo.format === "windows-exe" ? "Run" : (root.applicationInfo.format === "windows-msi" ? "Run installer" : "Install"); enabled: root.applicationInfo.valid && root.applicationInfo.installSupported && !root.appEngine.running; onClicked: { root.pendingFileAction = "install"; applicationActionDialog.open() } }
     Button { text: "Stop"; visible: root.appEngine.running; onClicked: root.appEngine.cancel() }
     Label { text: root.applicationInfo.valid ? (root.applicationInfo.launchSupported ? "Launch ready" : root.applicationInfo.launchError) : ""; color: root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true; font.pixelSize: 10 }
    Label { text: root.appEngine.status; color: root.appEngine.running ? "#b47a00" : root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true; font.pixelSize: 10 }
    TextArea { text: root.appEngine.output; readOnly: true; wrapMode: TextEdit.Wrap; color: root.fg; Layout.fillWidth: true; Layout.preferredHeight: 58; placeholderText: "Application output appears here."; background: Rectangle { color: root.panel; border.color: root.borderColor; radius: 6 } }
    }
   }
  }
  Label { text: root.controller.status; color: root.controller.running ? "#b47a00" : root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true }
  Label { text: "Command output"; color: root.fg; font.bold: true }
  ScrollView {
   Layout.fillWidth: true; Layout.fillHeight: true; clip: true
   TextArea { text: root.controller.output; readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap; color: root.fg; placeholderText: "Output from the last package operation appears here."; background: Rectangle { color: root.panel; border.color: root.borderColor; radius: 8 } }
  }
  Label { text: "Install/remove requires explicit confirmation and PolicyKit authentication. Nothing runs automatically."; color: root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true; font.pixelSize: 11 }
 }
}
