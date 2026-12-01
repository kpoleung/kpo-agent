import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 520
    height: 420
    minimumWidth: 420
    minimumHeight: 360
    visible: true
    title: qsTr("KPO Agent")
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false

    component ChoiceButton: Rectangle {
        property string label: ""
        property bool chosen: false
        signal clicked()
        implicitHeight: 48
        radius: Math.min(8, theme.radius)
        color: chosen ? theme.accent : "#2a2a2e"

        Label {
            anchors.centerIn: parent
            text: parent.label
            color: parent.chosen ? theme.accentForeground : "#f4f4f5"
            font.pixelSize: 16
        }

        MouseArea {
            anchors.fill: parent
            onClicked: parent.clicked()
        }
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.launch() }
    Shortcut { sequence: "G"; context: Qt.ApplicationShortcut; onActivated: backend.setBackend("grok") }
    Shortcut { sequence: "H"; context: Qt.ApplicationShortcut; onActivated: backend.setBackend("hermes") }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 28
            spacing: 16

            Label {
                text: qsTr("KPO Agent")
                font.pixelSize: 28
                font.bold: true
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Choose Grok Build or a local Hermes model, then start it.")
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                opacity: 0.75
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ChoiceButton {
                    label: qsTr("Grok Build")
                    chosen: backend.backend !== "hermes"
                    Layout.fillWidth: true
                    onClicked: backend.setBackend("grok")
                }

                ChoiceButton {
                    label: qsTr("Hermes")
                    chosen: backend.backend === "hermes"
                    Layout.fillWidth: true
                    onClicked: backend.setBackend("hermes")
                }
            }

            ColumnLayout {
                visible: backend.backend === "hermes"
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: qsTr("Model")
                    opacity: 0.75
                }

                ComboBox {
                    id: models
                    Layout.fillWidth: true
                    model: backend.models
                    textRole: "label"
                    valueRole: "value"
                    Material.roundedScale: theme.radius

                    function sync() {
                        var index = indexOfValue(backend.model)
                        if (index >= 0)
                            currentIndex = index
                    }

                    Component.onCompleted: sync()

                    Connections {
                        target: backend
                        function onChoiceChanged() { models.sync() }
                        function onModelsChanged() { models.sync() }
                    }

                    onActivated: backend.setModel(currentValue)
                }
            }

            Item { Layout.fillHeight: true }

            Label {
                text: backend.error
                visible: text !== ""
                wrapMode: Text.WordWrap
                color: "#ffb4ab"
                Layout.fillWidth: true
            }

            ChoiceButton {
                label: backend.backend === "hermes"
                       ? qsTr("Start Hermes · %1").arg(backend.modelLabel)
                       : qsTr("Start Grok Build")
                chosen: true
                Layout.fillWidth: true
                onClicked: backend.launch()
            }
        }

        Rectangle {
            anchors.fill: parent
            visible: win.helpVisible
            color: "#dd0e0e10"

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 56
                spacing: 10

                Label {
                    text: qsTr("Shortcuts")
                    font.pixelSize: 22
                    font.bold: true
                }
                Label { text: qsTr("Space  Start") }
                Label { text: qsTr("G  Grok Build") }
                Label { text: qsTr("H  Hermes") }
                Label { text: qsTr("Q  Quit") }
                Label { text: qsTr("?  Show or hide this list") }
            }
        }
    }
}
