import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import org.streetpea.chiaking
import "controls" as C

Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 40, 760) : 760
    height: parent ? parent.height - 40 : 600
    title: qsTr("Mouse and keyboard mode")
    modal: true
    standardButtons: Dialog.Close
    Material.roundedScale: Material.MediumScale
    onOpened: enabledCheck.forceActiveFocus(Qt.TabFocusReason)

    component PercentSlider: RowLayout {
        id: row
        property string label
        property int value
        property alias from: slider.from
        property alias to: slider.to
        signal changed(int percent)
        Label { text: row.label; Layout.preferredWidth: 200 }
        C.Slider {
            id: slider
            Layout.fillWidth: true
            stepSize: 1
            value: row.value
            onMoved: row.changed(Math.round(value))
        }
        Label { text: qsTr("%1 %").arg(row.value); Layout.preferredWidth: 60 }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        C.CheckBox {
            id: enabledCheck
            objectName: "kbmEnabled"
            text: qsTr("Enable, then press F8 during the stream to capture or release the mouse")
            checked: Chiaki.settings.kbmEnabled
            onToggled: Chiaki.settings.kbmEnabled = checked
        }
        PercentSlider {
            objectName: "kbmSensitivityX"
            label: qsTr("Horizontal sensitivity")
            from: 5; to: 500
            value: Chiaki.settings.kbmSensitivityX
            onChanged: percent => Chiaki.settings.kbmSensitivityX = percent
        }
        PercentSlider {
            label: qsTr("Vertical sensitivity")
            from: 5; to: 500
            value: Chiaki.settings.kbmSensitivityY
            onChanged: percent => Chiaki.settings.kbmSensitivityY = percent
        }
        PercentSlider {
            label: qsTr("Dead zone compensation")
            from: 0; to: 60
            value: Chiaki.settings.kbmDeadzone
            onChanged: percent => Chiaki.settings.kbmDeadzone = percent
        }
        PercentSlider {
            label: qsTr("Response curve")
            from: 30; to: 200
            value: Chiaki.settings.kbmCurve
            onChanged: percent => Chiaki.settings.kbmCurve = percent
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            opacity: 0.7
            text: qsTr("Raise the dead zone compensation until the smallest mouse movement moves the view. Response curve: below 100 % boosts slow movements, above 100 % softens them.")
        }

        ListView {
            id: list
            objectName: "kbmBindings"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Chiaki.settings.kbmBindings
            // Every change replaces the model; keep the place in the list.
            property real savedY: 0
            onMovementEnded: savedY = contentY
            onModelChanged: Qt.callLater(() => contentY = Math.max(0, Math.min(savedY, contentHeight - height)))
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: RowLayout {
                id: binding
                required property var modelData
                width: ListView.view.width - 20
                Label { text: binding.modelData.buttonName; Layout.preferredWidth: 180 }
                Repeater {
                    model: 2
                    C.Button {
                        required property int index
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        text: binding.modelData.inputs[index]
                        onClicked: {
                            list.savedY = list.contentY;
                            capture.show(binding.modelData, index);
                        }
                    }
                }
            }
        }
        C.Button {
            text: qsTr("Reset keys and settings")
            onClicked: Chiaki.settings.resetKbm()
        }
    }

    Dialog {
        id: capture
        objectName: "kbmCapture"
        property int button
        property int slot
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        // Escape can be bound, so it does not close.
        closePolicy: Popup.NoAutoClose
        Material.roundedScale: Material.MediumScale
        onOpened: area.forceActiveFocus()

        function show(binding, index) {
            title = binding.buttonName;
            button = binding.button;
            slot = index;
            open();
        }

        ColumnLayout {
            Rectangle {
                id: area
                objectName: "kbmCaptureArea"
                implicitWidth: 380
                implicitHeight: 140
                radius: 8
                color: "transparent"
                border.color: Material.accent
                // Wins over application shortcuts such as F11 or Ctrl combinations.
                Keys.onShortcutOverride: event => event.accepted = true
                Keys.onPressed: event => {
                    event.accepted = true;
                    if (event.isAutoRepeat || !event.nativeScanCode)
                        return;
                    Chiaki.settings.setKbmKey(capture.button, capture.slot, event.nativeScanCode);
                    capture.close();
                }
                Label {
                    anchors.centerIn: parent
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Press a key,\nor click or scroll in this box")
                }
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.AllButtons
                    // On release, so that the click does not reach the dialog below.
                    onReleased: mouse => {
                        Chiaki.settings.setKbmMouseButton(capture.button, capture.slot, mouse.button);
                        capture.close();
                    }
                    onWheel: wheel => {
                        if (!wheel.angleDelta.y || !capture.opened)
                            return;
                        Chiaki.settings.setKbmWheel(capture.button, capture.slot, wheel.angleDelta.y > 0);
                        capture.close();
                    }
                }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Button {
                    text: qsTr("Unbind")
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        Chiaki.settings.clearKbmBinding(capture.button, capture.slot);
                        capture.close();
                    }
                }
                Button {
                    text: qsTr("Cancel")
                    focusPolicy: Qt.NoFocus
                    onClicked: capture.close()
                }
            }
        }
    }
}
