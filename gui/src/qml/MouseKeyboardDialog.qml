import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import org.streetpea.chiaking
import "controls" as C

// A page rather than a popup: it is drawn like the other settings, on the opaque window background.
DialogView {
    id: dialog
    title: qsTr("Mouse and keyboard")
    buttonVisible: false

    component PercentSlider: ColumnLayout {
        id: row
        property string label
        property int value
        property alias from: slider.from
        property alias to: slider.to
        signal changed(int percent)
        Layout.fillWidth: true
        spacing: 0
        RowLayout {
            Label { text: row.label; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: qsTr("%1 %").arg(row.value) }
        }
        C.Slider {
            id: slider
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            stepSize: 1
            value: row.value
            onMoved: row.changed(Math.round(value))
        }
    }

    Item {
        id: page

        ColumnLayout {
            id: aiming
            enabled: !capture.visible
            anchors {
                top: parent.top
                left: parent.left
                margins: 30
            }
            width: Math.min(460, parent.width * 0.38)
            spacing: 6

            C.CheckBox {
                objectName: "kbmEnabled"
                firstInFocusChain: true
                text: qsTr("Enabled")
                checked: Chiaki.settings.kbmEnabled
                onToggled: Chiaki.settings.kbmEnabled = checked
            }
            PercentSlider {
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
            C.Button {
                text: qsTr("Reset keys and settings")
                onClicked: Chiaki.settings.resetKbm()
            }
            GridLayout {
                columns: 2
                columnSpacing: 20
                rowSpacing: 4
                Repeater {
                    model: ["F5", qsTr("Capture or release the mouse"), "F6 / F7", qsTr("Sensitivity"),
                            "F8 / F9", qsTr("Dead zone")]
                    Label {
                        required property int index
                        required property string modelData
                        text: modelData
                        font.pixelSize: 16
                        opacity: index % 2 ? 0.7 : 1
                    }
                }
            }
        }

        ListView {
            id: list
            objectName: "kbmBindings"
            enabled: !capture.visible
            anchors {
                top: parent.top
                bottom: parent.bottom
                left: aiming.right
                right: parent.right
                margins: 30
                leftMargin: 50
            }
            clip: true
            spacing: 4
            model: Chiaki.settings.kbmBindings
            // Every change replaces the model; keep the place in the list.
            property real savedY: 0
            onModelChanged: Qt.callLater(() => contentY = Math.max(0, Math.min(savedY, contentHeight - height)))
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: RowLayout {
                id: binding
                required property var modelData
                width: ListView.view.width - 20
                spacing: 10
                Label {
                    text: binding.modelData.buttonName
                    Layout.preferredWidth: 170
                    elide: Text.ElideRight
                }
                Repeater {
                    model: 2
                    C.Button {
                        required property int index
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Material.roundedScale: Material.SmallScale
                        leftPadding: 6
                        rightPadding: 6
                        text: binding.modelData.inputs[index]
                        onClicked: capture.show(binding.modelData, index)
                    }
                }
            }
        }

        // Covers the whole page, so that no click reaches what is below.
        Rectangle {
            id: capture
            objectName: "kbmCapture"
            property int button
            property int slot
            property string buttonName
            anchors.fill: parent
            visible: false
            color: Material.background

            function show(binding, index) {
                list.savedY = list.contentY;
                buttonName = binding.buttonName;
                button = binding.button;
                slot = index;
                visible = true;
                area.forceActiveFocus();
            }
            function close() {
                visible = false;
                dialog.forceActiveFocus();
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 20
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: capture.buttonName
                    font.pixelSize: 26
                    font.bold: true
                }
                Rectangle {
                    id: area
                    Layout.preferredWidth: 440
                    Layout.preferredHeight: 180
                    radius: 8
                    color: "transparent"
                    border.color: Material.accent
                    // Wins over application shortcuts, and lets Escape be bound.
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
                        onReleased: mouse => {
                            Chiaki.settings.setKbmMouseButton(capture.button, capture.slot, mouse.button);
                            capture.close();
                        }
                        onWheel: wheel => {
                            if (!wheel.angleDelta.y || !capture.visible)
                                return;
                            Chiaki.settings.setKbmWheel(capture.button, capture.slot, wheel.angleDelta.y > 0);
                            capture.close();
                        }
                    }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 10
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
}
