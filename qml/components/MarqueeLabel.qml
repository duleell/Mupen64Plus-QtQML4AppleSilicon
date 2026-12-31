import QtQuick
import QtQuick.Controls

Item {
    id: root
    property string text: ""
    property int fontSize: 12
    property color textColor: "white"
    property bool isBold: false
    property int sideMargin: 10

    // 内部逻辑仍然需要判断：文字是否比“视窗”宽
    readonly property bool isLongText: nameLabel.width > viewContainer.width

    function startMarquee() { if (isLongText) marqueeAnim.restart() }
    function stopMarquee() {
        marqueeAnim.stop()
        resetPosition()
    }

    function resetPosition() {
        // 短文字居中，长文字靠左(0)
        nameLabel.x = isLongText ? 0 : (viewContainer.width - nameLabel.width) / 2
    }

    // --- 裁剪视窗：它负责所有的边距和遮挡逻辑 ---
    Item {
        id: viewContainer
        anchors.fill: parent
        anchors.leftMargin: root.sideMargin
        anchors.rightMargin: root.sideMargin
        clip: true // 核心：文字在这里就被切断了

        Label {
            id: nameLabel
            text: root.text
            font.pixelSize: root.fontSize
            font.bold: root.isBold
            color: root.textColor
            width: contentWidth
            anchors.verticalCenter: parent.verticalCenter

            x: root.isLongText ? 0 : (parent.width - nameLabel.width) / 2

            SequentialAnimation on x {
                id: marqueeAnim
                running: false
                loops: Animation.Infinite

                PauseAnimation { duration: 800 }
                NumberAnimation {
                    from: 0
                    // 终点极其简单：容器宽度减去文字宽度即可
                    to: viewContainer.width - nameLabel.width
                    duration: Math.abs(to) * 20
                    easing.type: Easing.InOutQuad
                }
                PauseAnimation { duration: 1500 }
                PropertyAction { value: 0 }
            }
        }
    }

    // 基础监听，确保换游戏或缩放窗口时位置正确
    onWidthChanged: resetPosition()
    onTextChanged: resetPosition()
    Connections {
        target: nameLabel
        function onWidthChanged() { resetPosition() }
    }
}
