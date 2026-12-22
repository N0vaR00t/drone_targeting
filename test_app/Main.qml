import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {

    id: root
    width: Math.min(Screen.desktopAvailableWidth, 700)
    height: Math.min(Screen.desktopAvailableHeight, 900)
    x: (Screen.desktopAvailableWidth - width) / 2
    y: Screen.desktopAvailableHeight - height
    visible: true
    title: "Система Націлювання"

    property real altitude: 0
    property real windX: 0
    property real windY: 0
    property string targetType: "PERSONNEL"
    property string heightError: ""
    property string windXError: ""
    property string windYError: ""
    property string targetError: ""
    property string targetXError: ""
    property string targetYError: ""
    property string targetStrengthError: ""
    property string modelType: "hover"
    property var targetList: []

    function addTarget() {

        const validationError = targetInputValidator.validateTarget(targetXField.text, targetYField.text, targetHpField.text, targetSelector.currentText)

        if (validationError.length > 0) {
            targetError = validationError
            return
        }

        const x = Number(targetXField.text)
        const y = Number(targetYField.text)
        const hp = Number(targetHpField.text)

        root.targetList = root.targetList.concat([{
            x: x,
            y: y,
            hp: hp,
            type: targetSelector.currentText
        }])

        root.invalidateCalculation()
        targetError = ""
        targetXField.clear()
        targetYField.clear()
        targetHpField.clear()
    }

    function clearTargets() {
        root.targetList = []
        root.invalidateCalculation()
        targetError = ""
    }

    function invalidateCalculation() {
        sceneController.invalidate()
    }

    function runCalculation() {

        if (!heightField.acceptableInput) {
            heightError = "Помилка. Висота має бути більше за 0."
            return
        }
        if (!windXField.acceptableInput) {
            windXError = "Помилка. Введіть значення X."
            return
        }
        if (!windYField.acceptableInput) {
            windYError = "Помилка. Введіть значення Y."
            return
        }

        sceneController.calculate(
            Number(heightField.text),
            Number(windXField.text),
            Number(windYField.text),
            root.targetList,
            root.modelType
        )
    }

    component HeightField: TextField {
        placeholderText: "0"
        validator: heightValidator
    }

    component WindField: TextField {
        validator: windValidator
    }

    component ModelSelector: ComboBox {
        model: ["hover", "forward"]
    }

    component TargetSelector: ComboBox {
        model: ["PERSONNEL", "LOGISTICS", "APC", "TANK", "RADAR"]
    }

    ScrollView {

        id: contentScroll
        anchors.fill: parent
        anchors.margins: 20
        clip: true
        contentWidth: availableWidth

        Column {
            id: mainColumn
            width: contentScroll.availableWidth
            spacing: 6

        Label { text: "Висота:" }

        HeightField {
            id: heightField
            width: parent.width

            onTextEdited: {
                root.heightError = acceptableInput
                    ? "" : "Введіть чисто більше за 0."
                root.invalidateCalculation()
            }

            onActiveFocusChanged: {
                if (!activeFocus && !acceptableInput) {
                    root.heightError = "Помилка. Висота має бути більша за 0."
                }
            }

            onEditingFinished: {
                if (acceptableInput) {
                    root.altitude = Number(text)
                }
            }
        }

        Label {
            width: parent.width
            text: root.heightError
            color: "red"
            visible: root.heightError.length > 0
            wrapMode: Text.Wrap
        }

        Label { text: "Вітер:" }

        Row {
            width: parent.width
            spacing: 10

            Column {
                width: (parent.width - parent.spacing) / 2
                Label { text: "X:" }
                WindField {
                    id: windXField
                    width: parent.width
                    placeholderText: "-4.0"

                    onTextEdited: {
                        root.windXError = acceptableInput
                            ? "" : "Введіть значення X."
                        root.invalidateCalculation()
                    }

                    onActiveFocusChanged: {
                        if (!activeFocus && !acceptableInput) {
                            root.windXError = "Помилка. Введіть значення X."
                        }
                    }

                    onEditingFinished: {
                        if (acceptableInput) {
                            root.windX = Number(text)
                        }
                    }
                }
                Label {
                    width: parent.width
                    text: root.windXError
                    color: "red"
                    visible: root.windXError.length > 0
                    wrapMode: Text.Wrap
                }
            }

            Column {
                width: (parent.width - parent.spacing) / 2
                Label { text: "Y:" }

                WindField {
                    id: windYField
                    width: parent.width
                    placeholderText: "3.0"

                    onTextEdited: {
                        root.windYError = acceptableInput
                            ? "" : "Введіть значення Y."
                        root.invalidateCalculation()
                    }

                    onActiveFocusChanged: {
                        if (!activeFocus && !acceptableInput) {
                            root.windYError = "Помилка. Введіть значення Y."
                        }
                    }

                    onEditingFinished: {
                        if (acceptableInput) {
                            root.windY = Number(text)
                        }
                    }
                }

                Label {
                    width: parent.width
                    text: root.windYError
                    color: "red"
                    visible: root.windYError.length > 0
                    wrapMode: Text.Wrap
                }
            }
        }

        Label { text: "Цілі:" }

        Row {
            width: parent.width
            spacing: 10

            Column {
                width: (parent.width - parent.spacing) / 2
                Label { text: "X:" }

                WindField {
                    id: targetXField
                    width: parent.width
                    placeholderText: "X"

                    onTextEdited: {
                        root.targetXError = acceptableInput
                            ? "" : "Введіть значення X."
                        root.targetError = ""
                        root.invalidateCalculation()
                    }

                    onActiveFocusChanged: {
                        if (!activeFocus && !acceptableInput) {
                            root.targetXError = "Помилка. Введіть значення X."
                        }
                    }
                }

                Label {
                    width: parent.width
                    text: root.targetXError
                    color: "red"
                    visible: root.targetXError.length > 0
                    wrapMode: Text.Wrap
                }
            }

            Column {
                width: (parent.width - parent.spacing) / 2
                Label { text: "Y:" }

                WindField {
                    id: targetYField
                    width: parent.width
                    placeholderText: "Y"
                    
                    onTextEdited: {
                        root.targetYError = acceptableInput
                            ? "" : "Введіть значення Y."
                        root.targetError = ""
                        root.invalidateCalculation()
                    }

                    onActiveFocusChanged: {
                        if (!activeFocus && !acceptableInput) {
                            root.targetYError = "Помилка. Введіть значення Y."
                        }
                    }
                }

                Label {
                    width: parent.width
                    text: root.targetYError
                    color: "red"
                    visible: root.targetYError.length > 0
                    wrapMode: Text.Wrap
                }
            }
        }

        Row {
            width: parent.width
            spacing: 10

            Column {
                width: (parent.width - parent.spacing) / 2
                Label { text: "Міцність (HP):" }

                HeightField {
                    id: targetHpField
                    width: parent.width
                    placeholderText: "1"

                    onTextEdited: {
                        root.targetStrengthError = targetInputValidator.validateStrength(text)
                        root.targetError = ""
                        root.invalidateCalculation()
                    }

                    onActiveFocusChanged: {
                        if (!activeFocus)
                            root.targetStrengthError = targetInputValidator.validateStrength(text)
                    }
                }

                Label {
                    width: parent.width
                    text: root.targetStrengthError
                    color: "red"
                    visible: root.targetStrengthError.length > 0
                    wrapMode: Text.Wrap
                }
            }

            Column {
                width: (parent.width - parent.spacing) / 2
                Label { text: "Тип:" }

                TargetSelector {
                    id: targetSelector
                    width: parent.width
                    currentIndex: model.indexOf(root.targetType)

                    onActivated: {
                        root.targetType = currentText
                        root.invalidateCalculation()
                    }
                }
            }
        }

        Label {
            width: parent.width
            text: root.targetError
            color: "red"
            visible: root.targetError.length > 0
            wrapMode: Text.Wrap
        }

        Row {
            spacing: 10

            Button {
                text: "Додати ціль"
                onClicked: root.addTarget()
            }

            Button {
                text: "Очистити список"
                enabled: root.targetList.length > 0
                onClicked: root.clearTargets()
            }
        }

        Label {
            text: root.targetList.length > 0
                  ? "Цілей додано: " + root.targetList.length : "Цілі не додані"
            color: root.targetList.length > 0 ? palette.text : "red"
        }

        Repeater {
            model: root.targetList
            delegate: Label {
                required property var modelData
                width: mainColumn.width
                height: 24
                text: "X: " + modelData.x + " | Y: " + modelData.y + " | HP: " + modelData.hp + " | " + modelData.type
            }
        }

        Label { text: "Модель:" }

        ModelSelector {
            id: modelSelector
            width: parent.width
            currentIndex: model.indexOf(root.modelType)

            onActivated: {
                root.modelType = currentText
                root.invalidateCalculation()
            }
        }

        Button {
            text: "Розрахувати"
            width: parent.width
            onClicked: root.runCalculation()
        }

        Label {
            width: parent.width
            text: sceneController.error
            color: "red"
            visible: sceneController.error.length > 0
            wrapMode: Text.Wrap
        }

        Label {
            width: parent.width
            text: sceneController.resultText
            visible: sceneController.resultText.length > 0
            wrapMode: Text.Wrap
        }

        SceneView {
            width: parent.width
            height: 420
            targets: root.targetList
            draftTarget: targetInputValidator.validateTarget(targetXField.text, targetYField.text, targetHpField.text, targetSelector.currentText).length === 0

                         ? ({
                             x: Number(targetXField.text),
                             y: Number(targetYField.text),
                             type: targetSelector.currentText
                         }) : null

            windX: windXField.acceptableInput ? Number(windXField.text) : 0
            windY: windYField.acceptableInput ? Number(windYField.text) : 0
            result: sceneController.result
        }
        }
    }
}