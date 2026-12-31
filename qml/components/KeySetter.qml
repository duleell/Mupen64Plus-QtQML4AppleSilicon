import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material

RowLayout {
    id: root
    property string label: ""
    property string keyName: ""
    property int currentKey: SettingsModel[keyName] || 0

    spacing: 10
    Layout.fillWidth: true

    Label {
        text: root.label
        Layout.preferredWidth: 60
        elide: Text.ElideRight
    }

    TextField {
        id: inputField
        Layout.fillWidth: true
        // placeholderText: "None"
        horizontalAlignment: TextInput.AlignHCenter
        readOnly: true

        text: activeFocus ? "Press a Key..." : getQtKeyName(root.currentKey)

        background: Rectangle {
            // --- 修复点：添加 undefined 检查和备选颜色 ---
            color: inputField.activeFocus ?
                   (inputField.Material.accent !== undefined ? Qt.alpha(inputField.Material.accent, 0.1) : "#204488ff") :
                   "transparent"

            border.color: inputField.activeFocus ?
                          (inputField.Material.accent !== undefined ? inputField.Material.accent : "#4488ff") :
                          (inputField.Material.divider !== undefined ? inputField.Material.divider : "#c0c0c0")

            border.width: inputField.activeFocus ? 2 : 1
            radius: 4
        }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Escape) {
                inputField.focus = false;
                return;
            }
            if (event.key !== Qt.Key_Tab) {
                SettingsModel.setKeyCode(root.keyName, event.key);
                inputField.focus = false;
                event.accepted = true;
            }
        }
    }

    function getQtKeyName(key) {
        if (key <= 0) return "None";
        if (key >= Qt.Key_A && key <= Qt.Key_Z) return String.fromCharCode(key);
        if (key >= Qt.Key_0 && key <= Qt.Key_9) return String.fromCharCode(key);

        const specialKeys = {
            [Qt.Key_Up]: "Up", [Qt.Key_Down]: "Down",
            [Qt.Key_Left]: "Left", [Qt.Key_Right]: "Right",
            [Qt.Key_Space]: "Space", [Qt.Key_Return]: "Enter",
            [Qt.Key_Enter]: "Enter", [Qt.Key_Shift]: "Shift",
            [Qt.Key_Control]: "Ctrl", [Qt.Key_Alt]: "Alt",
            [Qt.Key_Z]: "Z"
        };
        return specialKeys[key] || "Key: " + key;
    }
}
