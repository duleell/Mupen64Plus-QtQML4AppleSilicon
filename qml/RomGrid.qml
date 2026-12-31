// RomGrid.qml
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Qt.labs.platform
import com.lijun.mupen64

GridView {
    id: root

    // 对外暴露的信号：当用户点击游戏时触发，带 ROM 路径
    signal startGame(string romPath)
    signal currentItemCoverChanged(string coverUrl)

    // 推荐的属性（可在 Main.qml 中设置）
    // 哪些卡片被点成了英文名（默认中文），key = fullGameId
    property var englishShown: ({})
    function setShowingEnglish(gameId, on) {
        var next = Object.assign({}, root.englishShown)
        if (on) next[gameId] = true
        else delete next[gameId]
        root.englishShown = next          // 换一个新对象，绑定才会刷新
    }
    function toggleEnglish(gameId) {
        root.setShowingEnglish(gameId, root.englishShown[gameId] !== true)
    }

    property int cellBaseWidth:  240
    property int cellBaseHeight: 180
    property real cellScale: 1.0  // 全局缩放比例，可用于响应式

    // 网格间距
    cellWidth: cellBaseWidth * cellScale
    cellHeight: cellBaseHeight * cellScale

    // 让内容居中且有边距
    anchors.fill: parent
    anchors.margins: 16

    clip: true
    focus: true  // 支持键盘导航

    // 模型由 C++ 提供（RomModel）
    model: romProxyModel

    // 每个格子的委托组件
    delegate: Item {
        id: cardItem
        width: root.cellWidth
        height: root.cellHeight

        readonly property string gameId: model.fullGameId
        // 中英切换状态按“文件路径”记：多个 ROM 共用同一个 serial（如几个汉化版 Zelda）时互不影响
        readonly property string romKey: model.path
        // 有对应英文名、并且被点过 -> 这一行改显示英文
        readonly property bool showingEnglish: !!model.englishName && root.englishShown[romKey] === true

        // 卡片容器
        Rectangle {
            id: card
            anchors.fill: parent
            anchors.margins: 8
            opacity: 0.8
            // radius: 12

            // 阴影效果
            Material.elevation: mouseArea.containsMouse ? 8 : 4
            Behavior on Material.elevation { NumberAnimation { duration: 180 } }

            // 背景色（Material 暗色友好）
            color: Material.background

            // 封面图
            Image {
                id: coverImage
                anchors.fill: parent
                anchors.margins: 4

                source: model.coverPath ? (model.coverPath + "?t=" + Date.now()) : "qrc:/qt/qml/Mupen64PlusQtQML/resources/images/not-found.png"

                // 增加这个处理，确保如果路径更新了立刻重新加载
                onSourceChanged: {
                    if (source.toString().startsWith("file:///")) {
                        // 某些情况下需要强制重绘
                        cache = false;
                        cache = true;
                    }
                }

                fillMode: Image.PreserveAspectCrop
                // 增加平滑处理，Apple Silicon 的 Retina 屏幕下效果更好
                mipmap: true
                asynchronous: true  // 异步加载，防止卡顿


                // 加载中占位符
                Rectangle {
                    anchors.fill: parent
                    color: "#2c2c2c"
                    visible: coverImage.status === Image.Null || coverImage.status === Image.Loading
                    radius: 8

                    BusyIndicator {
                        anchors.centerIn: parent
                        running: parent.visible
                    }
                }

                // 加载失败时显示占位图
                    onStatusChanged: {
                        if (status === Image.Error) {
                            source = "qrc:/qt/qml/Mupen64PlusQtQML/resources/images/not-found.png"
                        }
                    }
            }

            // 游戏名称（底部）：默认一行中文，点一下整行换成英文
            Rectangle {
                id: titleBar
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 36
                color: "#80000000"  // 半透明黑底

                MarqueeLabel {
                    id: marqueeLabel
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.topMargin: 7
                    height: 22
                    sideMargin: 12
                    text: cardItem.showingEnglish ? model.englishName : (model.goodName || "Unknown")
                    fontSize: 14
                    // 英文那面稍微暗一点，能看出已经切换过
                    textColor: cardItem.showingEnglish ? "#cfcfcf" : "white"
                    isBold: true
                }
            }

            // 鼠标悬停在封面上时，右上角显示 Region + Serial
            Rectangle {
                id: infoChip
                visible: mouseArea.containsMouse
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 8
                anchors.rightMargin: 8
                width: chipRow.implicitWidth + 16
                height: 22
                radius: 4
                color: "#cc000000"
                border.color: "#40ffffff"
                border.width: 1
                z: 20

                Row {
                    id: chipRow
                    anchors.centerIn: parent
                    spacing: 8

                    Label {
                        text: model.region || "Unknown"
                        color: "white"
                        font.pixelSize: 11
                        font.bold: true
                    }

                    Label {
                        text: model.fullGameId || "----"
                        color: "#8fd0ff"
                        font.pixelSize: 11
                        font.family: "Menlo"
                    }
                }
            }

            // 运行状态指示灯
            Rectangle {
                width: 12; height: 12
                radius: 6
                color: "#00FF00"
                visible: model.isRunning // 只有运行中才显示

                // 增加一个简单的呼吸动画，更有“运行中”的感觉
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    running: !!model.isRunning
                    NumberAnimation { from: 1.0; to: 0.3; duration: 800 }
                    NumberAnimation { from: 0.3; to: 1.0; duration: 800 }
                }
            }

            TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: contextMenu.open()
            }

            Menu {
                id: contextMenu
                property int pakOverride: -1
                onAboutToShow: pakOverride = SettingsModel.gamePak(cardItem.gameId)

                MenuItem {
                    text: "Set Custom Cover..."
                    onTriggered: coverDialog.open()
                }

                MenuSeparator { }

                MenuItem {
                    text: "Controller Pak: Follow settings"
                    checkable: true
                    checked: contextMenu.pakOverride === -1
                    onTriggered: {
                        SettingsModel.setGamePak(cardItem.gameId, -1)
                        contextMenu.pakOverride = -1
                    }
                }

                MenuItem {
                    text: "Controller Pak: Memory Pak (存档)"
                    checkable: true
                    checked: contextMenu.pakOverride === 2
                    onTriggered: {
                        SettingsModel.setGamePak(cardItem.gameId, 2)
                        contextMenu.pakOverride = 2
                    }
                }

                MenuItem {
                    text: "Controller Pak: Rumble Pak (震动)"
                    checkable: true
                    checked: contextMenu.pakOverride === 5
                    onTriggered: {
                        SettingsModel.setGamePak(cardItem.gameId, 5)
                        contextMenu.pakOverride = 5
                    }
                }
            }

            FileDialog {
                id: coverDialog
                title: "Select Cover Image ..."
                onAccepted: {
                    // 使用锁定后的 gameId
                    console.log("[Debug] Manually setting cover for:", cardItem.gameId);
                    CoverManager.setCustomCover(file, cardItem.gameId);
                }
            }

            // Hover 交互区域
            MouseArea {
                id: mouseArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor

                onEntered: {
                    marqueeLabel.startMarquee()
                }
                onExited: {
                    marqueeLabel.stopMarquee()
                }

                onDoubleClicked: {
                if (romModel.activePath === "") {
                        root.startGame(model.path)
                    } else {
                        console.log("拦截：已有游戏正在运行")
                    }
                }

                // 单击：点在名字栏上 -> 收起/展开英文行；点其他地方 -> 切换选中（背景跟着变）
                onClicked: (mouse) => {
                    if (model.englishName && mouse.y >= titleBar.y) {
                        root.toggleEnglish(cardItem.romKey)
                    }
                    root.currentIndex = index
                }

                // 放大动画
                ScaleAnimator on scale {
                    from: 1.0
                    to: mouseArea.containsMouse ? 1.2 : 1.0
                    duration: 180
                    easing.type: Easing.OutQuad
                }
            }

            Connections {
                target: CoverManager
                function onCoverDownloaded(gid, path) {
                    if (gid === cardItem.gameId) {
                        // 强制触发 Image 的重新加载
                        coverImage.source = path + "?t=" + Date.now()
                    }
                }
            }
        }
    }

    // 滚动条美化（可选）
    ScrollBar.vertical: ScrollBar {
        policy: ScrollBar.AsNeeded
    }

    // 键盘导航支持
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (currentItem) {
                root.startGame(currentItem.model.path)
            }
            event.accepted = true
        }
    }

    // 当模型改变时，自动滚动到顶部
    onModelChanged: currentIndex = 0

    // 当用户切换选中项时，发射信号通知 Main.qml
    onCurrentIndexChanged: {
        if (currentIndex >= 0) {
            // 这里不需要改动，proxyModel 会自动处理排序后的索引映射
            let cover = model.data(model.index(currentIndex, 0), RomModel.CoverPathRole);
            console.log("DEBUG: 排序后索引", currentIndex, " 封面:", cover);
            root.currentItemCoverChanged(cover || "");
        }
    }

}
