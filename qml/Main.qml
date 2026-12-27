import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root
    title: "AppBridge"
    width: bridge.preferences.windowWidth
    height: bridge.preferences.windowHeight
    minimumWidth: 760
    minimumHeight: 600
    onWidthChanged: bridge.savePreference("windowWidth", width)
    onHeightChanged: bridge.savePreference("windowHeight", height)
    property string query: ""
    property bool includeSystem: false
    property string logId: ""
    property var filteredApps: {
        let q = query.toLowerCase().trim()
        return bridge.apps.filter(a => (includeSystem || !a.system) &&
            (!q || a.name.toLowerCase().includes(q) || a.package.toLowerCase().includes(q)))
    }
    function deviceIndex() {
        for (let i=0; i<bridge.devices.length; ++i)
            if (bridge.devices[i].serial === bridge.serial) return i
        return -1
    }
    pageStack.initialPage: Kirigami.Page {
        id: page
        function launchApp(pkg, name) {
            bridge.launch(pkg, name, displayWidth.value, displayHeight.value, displayDpi.value, fps.currentValue, audio.checked, active.checked)
        }
        title: "Android applications"
        padding: Kirigami.Units.largeSpacing
        actions: [
            Kirigami.Action {
                text: "Wireless debugging"
                icon.name: "network-wireless"
                enabled: bridge.ready && !bridge.busy
                onTriggered: wireless.open()
            },
            Kirigami.Action {
                text: "Refresh devices"
                icon.name: "view-refresh"
                enabled: bridge.ready && !bridge.busy
                onTriggered: { bridge.refreshDevices(); bridge.refreshKde() }
            }
        ]
        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.largeSpacing
            Controls.Frame {
                Layout.fillWidth: true
                RowLayout {
                    anchors.fill: parent
                    spacing: Kirigami.Units.largeSpacing
                    Kirigami.Icon { source: "smartphone"; implicitWidth: 36; implicitHeight: 36 }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Controls.Label {
                            text: bridge.kdeStatus
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Controls.Label {
                            text: "ADB connection"
                            color: Kirigami.Theme.disabledTextColor
                        }
                        Controls.ComboBox {
                            id: deviceBox
                            Layout.fillWidth: true
                            model: bridge.devices
                            textRole: "label"
                            currentIndex: root.deviceIndex()
                            enabled: bridge.ready && !bridge.busy
                            onActivated: index => {
                                bridge.selectDevice(bridge.devices[index].serial)
                                currentIndex = Qt.binding(() => root.deviceIndex())
                            }
                        }
                    }
                    Controls.Button {
                        text: bridge.status.startsWith("Application discovery failed:") || bridge.status.startsWith("No app list parsed.") ? "Retry apps" : "Discover apps"
                        icon.name: "view-refresh"
                        Layout.preferredWidth: 152
                        Layout.minimumWidth: 152
                        Layout.maximumWidth: 152
                        enabled: bridge.ready && !bridge.busy && bridge.serial !== ""
                        onClicked: bridge.discoverApps()
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Kirigami.Units.gridUnit * 1.8
                Layout.minimumHeight: Kirigami.Units.gridUnit * 1.8
                Layout.maximumHeight: Kirigami.Units.gridUnit * 1.8
                Controls.Label {
                    text: bridge.status
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                }
                Controls.BusyIndicator {
                    running: bridge.busy
                    Layout.alignment: Qt.AlignVCenter
                    implicitWidth: 24
                    implicitHeight: 24
                    opacity: running ? 1 : 0
                }
                Controls.Button {
                    text: "Retry setup"
                    Layout.preferredWidth: 112
                    Layout.minimumWidth: 112
                    Layout.maximumWidth: 112
                    opacity: bridge.ready ? 0 : 1
                    enabled: !bridge.ready && !bridge.busy
                    onClicked: bridge.initialize()
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Kirigami.Units.largeSpacing
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 580
                    RowLayout {
                        Layout.fillWidth: true
                        Kirigami.SearchField {
                            Layout.fillWidth: true
                            placeholderText: "Search applications"
                            onTextChanged: root.query = text
                        }
                        Controls.CheckBox {
                            text: "System apps"
                            checked: root.includeSystem
                            onToggled: root.includeSystem = checked
                        }
                    }
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Controls.ScrollView {
                            anchors.fill: parent
                            clip: true
                            ListView {
                                id: appList
                                model: root.filteredApps
                                delegate: Controls.ItemDelegate {
                                    id: appItem
                                    required property var modelData
                                    width: ListView.view.width
                                    enabled: bridge.ready && bridge.serial !== "" && !bridge.busy
                                    onClicked: page.launchApp(modelData.package,modelData.name)
                                    contentItem: RowLayout {
                                        Kirigami.Icon {
                                            source: modelData.system ? "preferences-system" : "application-x-executable"
                                            implicitWidth: 32; implicitHeight: 32
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Controls.Label { text: modelData.name; textFormat: Text.PlainText; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Controls.Label { text: modelData.package; color: Kirigami.Theme.disabledTextColor; Layout.fillWidth: true; elide: Text.ElideRight }
                                        }
                                        Kirigami.Icon { source: "window-new"; implicitWidth: 20; implicitHeight: 20 }
                                    }
                                }
                            }
                        }
                        Kirigami.PlaceholderMessage {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - Kirigami.Units.largeSpacing * 2, 360)
                            visible: appList.count === 0
                            icon.name: "application-x-executable"
                            text: bridge.apps.length ? "No matching applications" : "Discover apps on your phone"
                            explanation: bridge.apps.length ? "Try another search or include system apps." : "Select an authorized ADB device to load its launchable applications."
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Controls.TextField {
                            id: manualPackage
                            Layout.fillWidth: true
                            placeholderText: "Package name, e.g. com.android.chrome"
                            onAccepted: if (manualLaunch.enabled) page.launchApp(text.trim(),text.trim())
                        }
                        Controls.Button {
                            id: manualLaunch
                            text: "Launch"
                            icon.name: "window-new"
                            enabled: bridge.ready && !bridge.busy && bridge.serial !== "" && manualPackage.text.trim().length > 0
                            onClicked: page.launchApp(manualPackage.text.trim(),manualPackage.text.trim())
                        }
                    }
                }
                ColumnLayout {
                    Layout.preferredWidth: 300
                    Layout.minimumWidth: 250
                    Layout.fillHeight: true
                    Controls.GroupBox {
                        title: "Display settings"
                        Layout.fillWidth: true
                        ColumnLayout {
                            anchors.fill: parent
                            Controls.Label { text: "Initial resolution" }
                            RowLayout {
                                Controls.SpinBox { id: displayWidth; from: 320; to: 3840; value: bridge.preferences.displayWidth; stepSize: 80; editable: true; onValueModified: bridge.savePreference("displayWidth", value); Layout.fillWidth: true }
                                Controls.Label { text: "×" }
                                Controls.SpinBox { id: displayHeight; from: 320; to: 3840; value: bridge.preferences.displayHeight; stepSize: 80; editable: true; onValueModified: bridge.savePreference("displayHeight", value); Layout.fillWidth: true }
                            }
                            RowLayout {
                                Controls.Label { text: "Density (DPI)"; Layout.fillWidth: true }
                                Controls.SpinBox { id: displayDpi; from: 80; to: 480; value: bridge.preferences.displayDpi; stepSize: 20; editable: true; onValueModified: bridge.savePreference("displayDpi", value) }
                            }
                            RowLayout {
                                Controls.Label { text: "Frame rate"; Layout.fillWidth: true }
                                Controls.ComboBox {
                                    id: fps
                                    model: [30, 60, 90, 120]
                                    currentIndex: Math.max(0, model.indexOf(bridge.preferences.fps))
                                    displayText: currentValue + " FPS"
                                    Layout.fillWidth: true
                                    onActivated: index => bridge.savePreference("fps", model[index])
                                }
                            }
                            Controls.CheckBox { id: audio; text: "Forward audio"; checked: bridge.preferences.audio; onToggled: bridge.savePreference("audio", checked) }
                            Controls.CheckBox { id: active; text: "Keep device active"; checked: bridge.preferences.keepActive; onToggled: bridge.savePreference("keepActive", checked) }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Kirigami.Heading { text: "Sessions"; level: 3; Layout.fillWidth: true }
                        Controls.ToolButton {
                            icon.name: "edit-clear"
                            text: "Clear finished"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: bridge.clearFinished()
                            Controls.ToolTip.text: text
                            Controls.ToolTip.visible: hovered
                        }
                        Controls.ToolButton {
                            icon.name: "process-stop"
                            text: "Stop all"
                            display: Controls.AbstractButton.IconOnly
                            enabled: bridge.sessions.some(s => s.active)
                            onClicked: bridge.stopAll()
                            Controls.ToolTip.text: text
                            Controls.ToolTip.visible: hovered
                        }
                    }
                    Controls.ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        ListView {
                            model: bridge.sessions
                            spacing: 6
                            delegate: Controls.Frame {
                                required property var modelData
                                width: ListView.view.width
                                ColumnLayout {
                                    anchors.fill: parent
                                    Controls.Label {
                                        text: modelData.name
                                        textFormat: Text.PlainText
                                        font.weight: Font.DemiBold
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Controls.Label {
                                        text: modelData.state
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Kirigami.Units.gridUnit * 1.4
                                        Layout.minimumHeight: Kirigami.Units.gridUnit * 1.4
                                        Layout.maximumHeight: Kirigami.Units.gridUnit * 1.4
                                        verticalAlignment: Text.AlignVCenter
                                        wrapMode: Text.NoWrap
                                        elide: Text.ElideRight
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Controls.Button {
                                            text: "Log"
                                            icon.name: "document-open"
                                            onClicked: {
                                                root.logId = modelData.id
                                                logDialog.path = modelData.path
                                                logDialog.open()
                                            }
                                        }
                                        Item { Layout.fillWidth: true }
                                        Controls.Button {
                                            text: "Stop"
                                            icon.name: "process-stop"
                                            enabled: modelData.active && modelData.state !== "Stopping"
                                            onClicked: bridge.stop(modelData.id)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        Controls.Dialog {
            id: wireless
            modal: true
            anchors.centerIn: parent
            width: Math.min(500, parent.width-40)
            title: "Wireless ADB"
            standardButtons: Controls.Dialog.Close
            onClosed: pairCode.clear()
            ColumnLayout {
                width: parent.width
                Controls.Label {
                    text: "On Android, open Developer options → Wireless debugging. Choose Pair device with pairing code. The pairing port and connection port are different."
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Controls.TextField { id: pairEndpoint; placeholderText: "Pairing IP:port"; Layout.fillWidth: true }
                Controls.TextField {
                    id: pairCode
                    placeholderText: "Six-digit pairing code"
                    echoMode: TextInput.Password
                    inputMethodHints: Qt.ImhDigitsOnly
                    maximumLength: 6
                    Layout.fillWidth: true
                }
                Controls.Button {
                    text: "Pair device"
                    enabled: !bridge.busy && pairEndpoint.text.length > 0 && pairCode.text.length === 6
                    onClicked: { bridge.pair(pairEndpoint.text.trim(),pairCode.text); pairCode.clear() }
                }
                Controls.Label { text: "Connection"; font.weight: Font.DemiBold }
                Controls.TextField { id: connectEndpoint; placeholderText: "Main Wireless debugging IP:port"; Layout.fillWidth: true }
                Controls.Button {
                    text: "Connect"
                    enabled: !bridge.busy && connectEndpoint.text.length > 0
                    onClicked: bridge.connectWireless(connectEndpoint.text.trim())
                }
                Controls.Label { text: bridge.status; textFormat: Text.PlainText; wrapMode: Text.NoWrap; elide: Text.ElideRight; Layout.preferredHeight: Kirigami.Units.gridUnit * 1.4; Layout.fillWidth: true }
            }
        }
        Controls.Dialog {
            id: logDialog
            property string path: ""
            title: "Session log"
            modal: true
            anchors.centerIn: parent
            width: Math.min(720,parent.width-30)
            height: Math.min(500,parent.height-30)
            standardButtons: Controls.Dialog.Close
            onOpened: logText.text = bridge.sessionLog(root.logId)
            ColumnLayout {
                anchors.fill: parent
                Controls.Label { text: logDialog.path; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
                Controls.ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Controls.TextArea {
                        id: logText
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        font.family: "monospace"
                    }
                }
                Controls.Button { text: "Refresh log"; onClicked: logText.text = bridge.sessionLog(root.logId) }
            }
        }
    }
}
