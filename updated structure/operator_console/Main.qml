import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: root

    width: Math.min(Screen.desktopAvailableWidth, 900)
    height: Math.min(Screen.desktopAvailableHeight, 900)
    visible: true
    title: "Операторська консоль"

    property int selectedIndex: -1
    property double selectedScenarioId: -1

    function selectedScenario() {
        if (selectedIndex < 0 ||
            selectedIndex >= scenarioModel.rowCount()) {
            return ({})
        }
        return scenarioModel.scenarioAt(selectedIndex)
    }

    function numberText(value, suffix) {
        return value === undefined || value === null
            ? "—" : String(value) + (suffix || "")
    }

    function selectScenario(index) {
        if (index < 0 || index >= scenarioModel.rowCount()) {
            selectedIndex = -1
            selectedScenarioId = -1
            return
        }
        selectedIndex = index
        selectedScenarioId = Number(scenarioModel.scenarioAt(index).id)
    }

    function restoreScenarioSelection() {
        for (let index = 0; index < scenarioModel.rowCount(); ++index) {
            if (Number(scenarioModel.scenarioAt(index).id)
                    === selectedScenarioId) {
                selectedIndex = index
                return
            }
        }

        if (scenarioModel.rowCount() > 0) {
            selectScenario(Math.min(
                Math.max(selectedIndex, 0), scenarioModel.rowCount() - 1))
        } else {
            selectScenario(-1)
        }
    }

    Connections {
        target: scenarioModel
        function onRowsInserted() {
            root.restoreScenarioSelection()
        }
        function onRowsRemoved() {
            root.restoreScenarioSelection()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 48
            radius: 6
            color: linkClient.connected ? "#2e7d32" : "#c62828"

            Label {
                anchors.centerIn: parent
                text: linkClient.connected
                    ? "Зв'язок є"
                    : "Немає зв'язку"
                      + (linkClient.secondsWithoutResponses > 0
                         ? " · " + linkClient.secondsWithoutResponses + " с"
                         : "")
                color: "white"
                font.bold: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            ColumnLayout {
                Layout.preferredWidth: 180
                Layout.maximumWidth: 180
                Layout.minimumWidth: 180
                Layout.fillHeight: true

                Label {
                    text: "Останні сценарії"
                    font.bold: true
                    font.pixelSize: 18
                }

                ListView {
                    id: scenarioList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: scenarioModel
                    currentIndex: root.selectedIndex

                    delegate: ItemDelegate {
                        required property int index
                        required property var scenarioId
                        required property var trajectoryModel
                        required property var weapon

                        width: ListView.view.width
                        highlighted: ListView.isCurrentItem
                        text: "#" + scenarioId
                              + " · " + trajectoryModel
                              + " · " + weapon

                        onClicked: {
                            root.selectScenario(index)
                            scenarioList.currentIndex = index
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: scenarioList.count === 0
                        text: "Сценарії очікуються"
                    }
                }
            }

            ScrollView {
                id: scenarioDetailsScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: Math.max(availableWidth, 612)

                ColumnLayout {
                    width: scenarioDetailsScroll.contentWidth
                    spacing: 10

                    Label {
                        text: root.selectedIndex >= 0
                            ? "Сценарій #" + root.selectedScenario().id
                            : "Сценарій не вибрано"
                        font.bold: true
                        font.pixelSize: 18
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        visible: root.selectedIndex >= 0

                        Label { text: "Модель:" }
                        Label {
                            text: root.selectedScenario().model || "—"
                        }

                        Label { text: "Висота:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().altitude, " м")
                        }

                        Label { text: "Вітер X:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().windX, " м/с")
                        }

                        Label { text: "Вітер Y:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().windY, " м/с")
                        }

                        Label { text: "Влучання:" }
                        Label {
                            text: root.numberText(
                                      root.selectedScenario().impactX, "")
                                  + ", "
                                  + root.numberText(
                                      root.selectedScenario().impactY, "")
                        }

                        Label { text: "Скид:" }
                        Label {
                            text: root.numberText(
                                      root.selectedScenario().releaseX, "")
                                  + ", "
                                  + root.numberText(
                                      root.selectedScenario().releaseY, "")
                        }

                        Label { text: "Боєприпас:" }
                        Label {
                            text: root.selectedScenario().weapon || "—"
                        }

                        Label { text: "Радіус:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().radius)
                        }

                        Label { text: "Знищено:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().destroyed)
                        }

                        Label { text: "Сума цінності:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().valueSum)
                        }

                        Label { text: "Ціна:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().weaponPrice)
                        }

                        Label { text: "Чистий ефект:" }
                        Label {
                            text: root.numberText(
                                root.selectedScenario().net)
                        }
                    }

                    SceneView {
                        Layout.fillWidth: true
                        visible: root.selectedIndex >= 0

                        targets: root.selectedIndex >= 0
                            ? (root.selectedScenario().targets || [])
                            : []
                        windX: root.selectedIndex >= 0
                            ? Number(root.selectedScenario().windX || 0)
                            : 0
                        windY: root.selectedIndex >= 0
                            ? Number(root.selectedScenario().windY || 0)
                            : 0
                        result: root.selectedIndex >= 0 ? ({
                            weapon: root.selectedScenario().weapon || "",
                            radius: Number(root.selectedScenario().radius || 0),
                            impactX: Number(root.selectedScenario().impactX || 0),
                            impactY: Number(root.selectedScenario().impactY || 0),
                            releaseX: Number(root.selectedScenario().releaseX || 0),
                            releaseY: Number(root.selectedScenario().releaseY || 0)
                        }) : ({})
                    }
                }
            }
        }
    }
}
