import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

import Mupen64PlusQtQML

Page {
    id: root
    title: "Settings"

    implicitWidth: 600
    implicitHeight: 360

    // 暴露给外部
    property alias romDirectoryText: romDirField.text
    property alias videoPluginValue: videoPluginCombo.currentText
    property alias isDarkTheme: themeSwitch.checked
    property alias autoScan: autoScanSwitch.checked

    // 信号：目录改变时发出（Browse 后立即刷新列表用）
    signal romDirectoryChanged(string newPath)

    ScrollView {
        anchors.fill: parent
        anchors.margins: 10
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            id: column
            width: parent.width
            anchors.margins: 20
            spacing: 16

            // 定义一个统一的标签宽度变量，方便统一修改
            property int labelWidth: 100

            // ---------------- 输入页状态 ----------------
            property string pendingAction: ""

            function deviceKey(i) { return ["keyboard", "wired", "bluetooth"][i] }
            function deviceIndex(key) {
                const i = ["keyboard", "wired", "bluetooth"].indexOf(key)
                return i < 0 ? 0 : i
            }

            function refreshBindings() {
                bindingModel.clear()
                const idx = playerTabs.currentIndex
                const acts = SettingsModel.actions()
                for (let i = 0; i < acts.length; ++i)
                    bindingModel.append({ "action": acts[i],
                                          "label": SettingsModel.bindingLabel(idx, acts[i]) })
            }

            function syncPlayer() {
                const idx = playerTabs.currentIndex
                deviceCombo.currentIndex = deviceIndex(SettingsModel.playerDevice(idx))
                padCombo.currentIndex = SettingsModel.playerPad(idx)
                const pakIdx = [1, 2, 5].indexOf(SettingsModel.playerPak(idx))
                pakCombo.currentIndex = pakIdx < 0 ? 0 : pakIdx
                pendingAction = ""
                refreshBindings()
            }

            function beginCapture(action) {
                pendingAction = action
                captureTimeout.restart()
                if (deviceCombo.currentIndex === 0) {
                    keyCatcher.forceActiveFocus()
                } else {
                    GamepadManager.startCapture(padCombo.currentIndex)
                }
            }

            Timer {
                id: captureTimeout
                interval: 10000
                repeat: false
                onTriggered: {
                    if (column.pendingAction !== "") {
                        GamepadManager.stopCapture()
                        column.pendingAction = ""
                    }
                }
            }

            ListModel { id: bindingModel }

            Connections {
                target: SettingsModel
                function onPlayerChanged(player) {
                    if (player === playerTabs.currentIndex)
                        column.refreshBindings()
                }
            }

            Connections {
                target: GamepadManager
                function onCaptured(deviceIndex, binding) {
                    if (column.pendingAction === "" || deviceCombo.currentIndex === 0)
                        return
                    SettingsModel.setPlayerPad(playerTabs.currentIndex, deviceIndex)
                    SettingsModel.setBinding(playerTabs.currentIndex, column.pendingAction, binding)
                    column.pendingAction = ""
                    column.refreshBindings()
                }
            }

            Component.onCompleted: {
                GamepadManager.refresh()
                column.syncPlayer()
            }

            Label {
                text: "General Settings"
                font.pixelSize: 22
                font.bold: true
                Layout.bottomMargin: 10
            }

            // ROM 目录选择
            RowLayout {
                spacing: 15
                Layout.fillWidth: true

                Label {
                    text: "ROM Directory:"
                    Layout.preferredWidth: column.labelWidth // 固定宽度实现对齐
                }

                TextField {
                    id: romDirField
                    Layout.fillWidth: true
                    readOnly: true
                    placeholderText: "No directory selected"

                    text: SettingsModel.romDirectory || ""

                    Component.onCompleted: {
                        console.log("SettingsPage init path:", SettingsModel.romDirectory)
                    }
                }

                Button {
                    text: "Browse"
                    onClicked: {
                        // 1. 获取当前已有的路径
                        let currentPath = SettingsModel.romDirectory;

                        // 2. 检查路径是否为空且是否存在
                        // 如果没有，我们简单判断字符串是否为空
                        if (currentPath && currentPath !== "") {
                            romDirDialog.currentFolder = "file://" + currentPath;
                        } else {
                            // 3. 否则使用默认的 Documents 目录 (来自 QtCore 的 StandardPaths)
                            romDirDialog.currentFolder = StandardPaths.writableLocation(StandardPaths.DocumentsLocation);
                        }

                        romDirDialog.open();
                    }
                }
            }

            // 插件选择
            RowLayout {
                spacing: 15
                Layout.fillWidth: true
                Label {
                    text: "Video Plugin:"
                    Layout.preferredWidth: column.labelWidth // 同样的固定宽度
                }
                ComboBox {
                    id: videoPluginCombo
                    Layout.fillWidth: true
                    model: ["mupen64plus-video-parallel.dylib", "mupen64plus-video-GLideN64", "mupen64plus-video-rice"]
                    // 1. 启动时自动定位到当前设置的插件
                    Component.onCompleted: {
                        currentIndex = find(SettingsModel.videoPlugin)
                    }

                    // 2. 当用户切换选项时，立即更新单例模型
                    onActivated: {
                        SettingsModel.videoPlugin = currentText
                        console.log("Video plugin updated to:", currentText)
                    }
                }
            }

            // 自动扫描开关
            SwitchDelegate {
                id: autoScanSwitch
                text: "Auto scan ROMs on startup"
                Layout.fillWidth: true
                checked: SettingsModel.autoScanOnStartup
                // 调整左侧内边距，使其与上方的 Label 对齐
                leftPadding: 0
            }

            // 主题切换开关
            SwitchDelegate {
                id: themeSwitch
                text: checked ? "Dark Mode" : "Light Mode"
                Layout.fillWidth: true
                checked: SettingsModel.theme === "Dark"
                leftPadding: 0
            }

            MenuSeparator {
                Layout.fillWidth: true
                Layout.topMargin: 10
                Layout.bottomMargin: 10
            }

            Label {
                text: "Input Settings"
                font.pixelSize: 22
                font.bold: true
            }

            // ---------------- 1P ~ 4P ----------------
            TabBar {
                id: playerTabs
                Layout.fillWidth: true
                onCurrentIndexChanged: column.syncPlayer()
                TabButton { text: "1P" }
                TabButton { text: "2P" }
                TabButton { text: "3P" }
                TabButton { text: "4P" }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: "Device:"
                    Layout.preferredWidth: 100
                }

                ComboBox {
                    id: deviceCombo
                    Layout.preferredWidth: 230
                    model: ["Keyboard", "Wired Gamepad", "Bluetooth Gamepad"]
                    onActivated: {
                        SettingsModel.setPlayerDevice(playerTabs.currentIndex, column.deviceKey(currentIndex))
                        SettingsModel.resetPlayer(playerTabs.currentIndex)   // 换设备类型就换成该类型的默认映射
                        column.refreshBindings()
                    }
                }

                ComboBox {
                    id: padCombo
                    visible: deviceCombo.currentIndex > 0
                    Layout.preferredWidth: 230
                    model: GamepadManager.devices
                    textRole: "name"
                    onActivated: SettingsModel.setPlayerPad(playerTabs.currentIndex, currentIndex)
                }

                Button {
                    text: "Refresh"
                    visible: deviceCombo.currentIndex > 0
                    onClicked: GamepadManager.refresh()
                }

                Item { Layout.fillWidth: true }
            }

            // 扩展包 / 震动
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: "Controller Pak:"
                    Layout.preferredWidth: 100
                }

                ComboBox {
                    id: pakCombo
                    Layout.preferredWidth: 230
                    model: ["None", "Memory Pak", "Rumble Pak"]
                    onActivated: SettingsModel.setPlayerPak(playerTabs.currentIndex,
                                                           [1, 2, 5][currentIndex])
                }

                Button {
                    text: "Test Rumble"
                    visible: deviceCombo.currentIndex > 0
                    enabled: padCombo.currentIndex >= 0
                    onClicked: GamepadManager.rumble(padCombo.currentIndex, 80, 400)
                }

                Label {
                    visible: deviceCombo.currentIndex > 0 && pakCombo.currentIndex !== 2
                    text: "游戏内震动需要把 Controller Pak 选成 Rumble Pak"
                    color: "#888888"
                }

                Item { Layout.fillWidth: true }
            }

            // 键盘 -> 键盘图；手柄 -> N64 手柄图
            Image {
                id: deviceImage
                Layout.fillWidth: true
                Layout.preferredHeight: 220
                fillMode: Image.PreserveAspectFit
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                Layout.bottomMargin: 6
                source: deviceCombo.currentIndex === 0
                        ? "qrc:/qt/qml/Mupen64PlusQtQML/resources/images/keyboard.png"
                        : "qrc:/qt/qml/Mupen64PlusQtQML/resources/images/controller.png"
            }

            GroupBox {
                title: "Player %1 Bindings".arg(playerTabs.currentIndex + 1)
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    GridLayout {
                        columns: 2
                        columnSpacing: 24
                        rowSpacing: 8
                        Layout.fillWidth: true

                        Repeater {
                            model: bindingModel
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Label {
                                    text: model.action + ":"
                                    Layout.preferredWidth: 96
                                }

                                TextField {
                                    Layout.fillWidth: true
                                    readOnly: true
                                    horizontalAlignment: TextInput.AlignHCenter
                                    text: column.pendingAction === model.action ? "Press…" : model.label

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: column.beginCapture(model.action)
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        Button {
                            text: "Reset to defaults"
                            onClicked: {
                                SettingsModel.resetPlayer(playerTabs.currentIndex)
                                column.refreshBindings()
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            visible: column.pendingAction !== ""
                            text: deviceCombo.currentIndex === 0
                                  ? "Press a key (Esc to cancel)…"
                                  : "Press a button / move a stick (Esc to cancel)…"
                            color: Material.accent
                        }
                    }
                }
            }

            MenuSeparator {
                Layout.fillWidth: true
                Layout.topMargin: 10
                Layout.bottomMargin: 10
            }

            Label {
                text: "Mupen64Plus Hotkeys"
                font.pixelSize: 22
                font.bold: true
                Layout.bottomMargin: 10
            }

            GroupBox {
                title: "Emulator Control Hotkeys"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 20

                    RowLayout {
                        Layout.fillWidth: true

                        Label { text: "Save State: F5"; Layout.fillWidth: true }
                        Label { text: "Load State: F7"; Layout.fillWidth: true }
                        Label { text: "Slot Select: 0 - 9"; Layout.fillWidth: true }
                    }

                    Label {
                        text: "Toggle fullscreen mode: Option + Enter"
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    // 键盘捕获层：正在等待按键时才有焦点
    Item {
        id: keyCatcher
        anchors.fill: parent
        z: 50
        // 只在键盘模式下抢焦点；手柄模式不要吃掉按键
        enabled: column.pendingAction !== "" && deviceCombo.currentIndex === 0
        focus: column.pendingAction !== "" && deviceCombo.currentIndex === 0

        Keys.onPressed: (event) => {
            if (column.pendingAction === "") return
            if (event.key === Qt.Key_Escape) {
                column.pendingAction = ""
                event.accepted = true
                return
            }
            SettingsModel.setBinding(playerTabs.currentIndex, column.pendingAction, "k:" + event.key)
            column.pendingAction = ""
            column.refreshBindings()
            event.accepted = true
        }
    }

    FolderDialog {
        id: romDirDialog
        title: "Select ROM Directory"

        onAccepted: {
            let localPath = decodeURIComponent(selectedFolder.toString().substring(7));
            romDirField.text = localPath;
            root.romDirectoryChanged(localPath);  // 发出信号
            console.log("Browse selected path:", localPath)
        }
    }
}
