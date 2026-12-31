import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Config

import Mupen64PlusQtQML

ApplicationWindow {
    id: root
    width: 1000
    height: 800
    visible: true
    title: "Mupen64Plus-Qt QML"

    property string currentSelectedCover: ""

    // Material 暗色主题（推荐）
    Material.theme: Material.Dark
    Material.accent: Material.Blue
    Material.primary: Material.color(Material.Blue, Material.Shade800)
    Material.foreground: "white"

    // 1. 底色层
    Rectangle {
        anchors.fill: parent
        color: "#121212"
    }

    // 2. 新增：背景封面图层
    Image {
        id: bgImage
        anchors.fill: parent
        // 自动处理 file:// 前缀逻辑已经在下面信号里处理了，这里直接绑定
        source: root.currentSelectedCover
        fillMode: Image.PreserveAspectCrop
        opacity: 1 // 降低透明度，让列表更清晰
        visible: source !== ""

        // 只有在 QtQuick.Effects 导入后，这里才不会报错
        layer.enabled: true
        layer.effect: MultiEffect {
            blurEnabled: true
            blur: 1.0
            brightness: -0.2
            autoPaddingEnabled: true
        }

        // 添加一个渐变过渡，换背景时不突兀
        Behavior on source {
            SequentialAnimation {
                NumberAnimation { target: bgImage; property: "opacity"; to: 0; duration: 200 }
                PropertyAction { target: bgImage; property: "source" }
                NumberAnimation { target: bgImage; property: "opacity"; to: 0.4; duration: 400 }
            }
        }
    }

    // 标题栏 / 工具栏（可选，macOS/Windows 风格）
    header: ToolBar {
        height: 48
        Material.background: Material.color(Material.Grey, Material.Shade900)

        RowLayout {
            anchors.fill: parent
            spacing: 16

            // 标题：主界面是应用名，设置模式下变成 Settings
            Label {
                text: root.settingsOpen ? "Settings" : root.title
                font.pixelSize: 18
                font.bold: true
                color: "white"
                Layout.leftMargin: 16
            }

            Item { Layout.fillWidth: true }

            // --- 主界面 ---
            ToolButton {
                text: "Settings"
                icon.name: "settings"
                visible: !root.settingsOpen
                onClicked: root.openSettings()
            }

            // --- 设置模式：OK / Cancel 直接摆在标题栏上 ---
            ToolButton {
                text: "Cancel"
                visible: root.settingsOpen
                onClicked: root.closeSettings(false)
            }

            ToolButton {
                text: "OK"
                visible: root.settingsOpen
                Material.foreground: Material.accent
                font.bold: true
                onClicked: root.closeSettings(true)
            }
        }
    }

    // 1. 实例化 RomModel
    RomModel {
        id: romModel

        // 2. 现代化的初始化扫描
        Component.onCompleted: {
            if (SettingsModel.autoScanOnStartup && SettingsModel.romDirectory !== "") {
                scanDirectory(SettingsModel.romDirectory)
            }
        }
    }

    // 3. 定义排序代理模型
    SortProxyModel {
        id: romProxyModel
        sourceModel: romModel
        // 设置排序依据的 Role 名 (对应 RomModel::GoodNameRole) [cite: 57]
        sortRole: RomModel.GoodNameRole
        sortCaseSensitivity: Qt.CaseInsensitive

        // 默认开启升序排序
        Component.onCompleted: {
            romProxyModel.sort(0, Qt.AscendingOrder)

            console.log("DEBUG: GoodNameRole value is:", RomModel.GoodNameRole)
        }
    }

    // 4. 将 RomGrid 的 model 指向代理模型
    RomGrid {
        id: romGrid
        anchors.fill: parent
        model: romProxyModel
        onStartGame: (path) => {
            root.activeFocusItem.focus = false;

            // 1. 启动游戏
            EmulatorHandler.startGame(path, SettingsModel.videoPlugin)
            console.log("正在启动游戏...")


            // 2. 将主窗口设为不置顶: Window.lower()，甚至可以最小化: Window.Minimized，确保模拟器浮现**
            root.visibility = Window.Minimized
        }

        onCurrentItemCoverChanged: (coverUrl) => {
            if (romModel.activePath === "") {
                if (coverUrl !== "" && !coverUrl.startsWith("qrc") && !coverUrl.startsWith("file")) {
                    root.currentSelectedCover = "file://" + coverUrl;
                } else {
                    root.currentSelectedCover = coverUrl;
                }
            }

            console.log("背景图已更新为:", currentSelectedCover)

        }
    }

    // 4. 设置页：整页覆盖在 ROM 墙上面，弹簧动画滑入/滑出
    property var settingsSnapshot: ({})
    property bool settingsOpen: false

    function openSettings() {
        settingsSnapshot = SettingsModel.snapshot()
        settingsOpen = true
        settingsOverlay.forceActiveFocus()
    }

    function closeSettings(accept) {
        if (accept) {
            SettingsModel.romDirectory = settingsPage.romDirectoryText
            SettingsModel.videoPlugin = settingsPage.videoPluginValue
            SettingsModel.autoScanOnStartup = settingsPage.autoScan
            SettingsModel.theme = settingsPage.isDarkTheme ? "Dark" : "Light"
            console.log("所有设置已保存到 C++ 层")
        } else {
            SettingsModel.restore(settingsSnapshot)   // 取消：整体回滚
            settingsPage.romDirectoryText = SettingsModel.romDirectory
        }

        settingsOpen = false          // 面板自己弹簧滑出

        // 目录可能变了（或取消后要还原），重新扫一遍并排序
        if (SettingsModel.romDirectory !== "") {
            romModel.scanDirectory(SettingsModel.romDirectory)
            romProxyModel.sort(0, Qt.AscendingOrder)
        }
    }

    Item {
        id: settingsOverlay
        anchors.fill: parent
        z: 100
        clip: true
        // 完全滑出后就不再渲染/接收事件
        visible: settingsPanel.y < height - 1
        enabled: root.settingsOpen
        focus: root.settingsOpen

        Keys.onEscapePressed: root.closeSettings(false)
        Keys.onReturnPressed: root.closeSettings(true)

        // 整块面板：y 上做弹簧，滑入 0，滑出到窗口下方
        Item {
            id: settingsPanel
            width: settingsOverlay.width
            height: settingsOverlay.height
            y: root.settingsOpen ? 0 : settingsOverlay.height

            Behavior on y {
                SpringAnimation {
                    spring: 3.6
                    damping: 0.45
                    mass: 1.0
                    epsilon: 0.3
                }
            }

            SettingsPage {
                id: settingsPage
                anchors.fill: parent

                // Browse 完先切过去看看效果；点取消会被快照还原
                onRomDirectoryChanged: (newPath) => {
                    romModel.scanDirectory(newPath)
                    romProxyModel.sort(0, Qt.AscendingOrder)
                }
            }
        }
    }

    footer: ToolBar {
        Label {
            anchors.centerIn: parent
            // 直接绑定到 romModel 实例
            text: "Loaded " + romModel.count + " ROMs"
        }
    }

    // 当游戏结束时，再通过信号把主窗口恢复：
    Connections {
        target: EmulatorHandler

        // 只有收到“启动成功”信号，灯才亮
        function onGameStartedWithPath(path) {
            console.log("信号已收到，正在运行路径:", path);
            romModel.activePath = path;
        }

        function onGameFinished(exitCode) {
            console.log("游戏结束，退出码:", exitCode);
            // 收到结束信号，熄灭
            romModel.activePath = "";

            let currentIdx = romGrid.currentIndex;
                if (currentIdx >= 0) {
                    let currentCover = romModel.data(romModel.index(currentIdx, 0), RomModel.CoverPathRole);
                    currentSelectedCover = currentCover || "";
                }

            root.show();
            root.raise(); // 提至顶层
            root.requestActivate(); // 激活窗口

            // 额外保险：如果窗口缩到后台了，强制恢复状态
            if (root.visibility === Window.Minimized) {
                root.visibility = Window.Windowed
            }
        }
    }

    // 全局快捷键示例（可选）
    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: Qt.quit()
    }

    // 存档：按 F5
    Shortcut {
        sequence: "F5"
        enabled: romModel.activePath !== "" // 仅在游戏运行时启用
        onActivated: {
            console.log("正在保存进度到插槽 0...")
            EmulatorHandler.saveState(0)
        }
    }

    // 读档：按 F7
    Shortcut {
        sequence: "F7"
        enabled: romModel.activePath !== ""
        onActivated: {
            console.log("正在读取插槽 0 的进度...")
            EmulatorHandler.loadState(0)
        }
    }
}
