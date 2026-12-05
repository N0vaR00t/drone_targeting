import QtQuick
import QtQuick.Controls

Item {
    id: scene

    implicitHeight: 370
    property var targets: null
    property var draftTarget: null
    property real windX: 0
    property real windY: 0
    property var result: ({})

    function colorFor(type) {
        if (type === "PERSONNEL") return "#2878b5"
        if (type === "LOGISTICS") return "#27945b"
        if (type === "APC") return "#d58b19"
        if (type === "TANK") return "#c54444"
        return "#8055a5"
    }

    function drawTarget(ctx, x, y, type) {
        const size = 7
        ctx.beginPath()
        ctx.arc(x, y, size, 0, Math.PI * 2)
        ctx.fillStyle = colorFor(type)
        ctx.fill()
        ctx.strokeStyle = "#ffffff"
        ctx.lineWidth = 1.5
        ctx.stroke()
    }

    Column {
        anchors.fill: parent
        spacing: 6

        Label {
            text: "Сцена"
            font.bold: true
            font.pixelSize: 18
        }

        Canvas {
            id: canvas
            width: parent.width
            height: 300
            antialiasing: true

            onPaint: {
                const ctx = getContext("2d")
                ctx.fillStyle = "#f5f7fa"
                ctx.fillRect(0, 0, width, height)

                let minX = 0, maxX = 0, minY = 0, maxY = 0

                function include(x, y) {
                    minX = Math.min(minX, x)
                    maxX = Math.max(maxX, x)
                    minY = Math.min(minY, y)
                    maxY = Math.max(maxY, y)
                }

                const count = scene.targets ? scene.targets.length : 0

                for (let i = 0; i < count; ++i) {
                    const target = scene.targets[i]
                    include(target.x, target.y)
                }

                if (scene.draftTarget)
                    include(scene.draftTarget.x, scene.draftTarget.y)

                const hasResult = scene.result && scene.result.weapon
                const radius = hasResult ? scene.result.radius : 0

                if (hasResult) {
                    include(scene.result.impactX - radius, scene.result.impactY - radius)
                    include(scene.result.impactX + radius, scene.result.impactY + radius)
                    include(scene.result.releaseX, scene.result.releaseY)
                }

                const windStartX = minX
                const windStartY = minY
                include(windStartX + scene.windX, windStartY + scene.windY)
                const padding = Math.max(maxX - minX, maxY - minY, 1) * 0.08
                minX -= padding
                maxX += padding
                minY -= padding
                maxY += padding

                const margin = 30
                const scale = Math.min((width - margin * 2) / Math.max(maxX - minX, 1), (height - margin * 2) / Math.max(maxY - minY, 1))
                const centerX = (minX + maxX) / 2
                const centerY = (minY + maxY) / 2
                function px(x) { return width / 2 + (x - centerX) * scale }
                function py(y) { return height / 2 - (y - centerY) * scale }

                ctx.strokeStyle = "#cbd3dc"
                ctx.lineWidth = 1
                ctx.strokeRect(margin, margin, width - margin * 2, height - margin * 2)
                ctx.strokeStyle = "#7b8794"
                ctx.beginPath()

                if (minX <= 0 && maxX >= 0) {
                    ctx.moveTo(px(0), margin)
                    ctx.lineTo(px(0), height - margin)
                }

                if (minY <= 0 && maxY >= 0) {
                    ctx.moveTo(margin, py(0))
                    ctx.lineTo(width - margin, py(0))
                }

                ctx.stroke()
                ctx.fillStyle = "#526171"
                ctx.font = "12px sans-serif"
                ctx.fillText("X (м)", width - 48, height - 8)
                ctx.fillText("Y ↑", 6, 18)

                for (let i = 0; i < count; ++i) {
                    const target = scene.targets[i]
                    const x = px(target.x), y = py(target.y)
                    drawTarget(ctx, x, y, target.type)
                    ctx.fillStyle = "#263341"
                    ctx.font = "11px sans-serif"
                    ctx.fillText(String(i + 1), x + 9, y - 8)
                }

                if (scene.draftTarget) {
                    const x = px(scene.draftTarget.x), y = py(scene.draftTarget.y)
                    drawTarget(ctx, x, y, scene.draftTarget.type)
                    ctx.strokeStyle = "#263341"
                    ctx.beginPath()
                    ctx.arc(x, y, 10, 0, Math.PI * 2)
                    ctx.stroke()
                    ctx.fillStyle = "#263341"
                }

                if (hasResult) {
                    const ix = px(scene.result.impactX), iy = py(scene.result.impactY)
                    const rx = px(scene.result.releaseX), ry = py(scene.result.releaseY)
                    ctx.beginPath()
                    ctx.arc(ix, iy, radius * scale, 0, Math.PI * 2)
                    ctx.strokeStyle = "#d34b45"
                    ctx.lineWidth = 2
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(rx, ry)
                    ctx.lineTo(ix, iy)
                    ctx.strokeStyle = "#a51f1a"
                    ctx.lineWidth = 2
                    ctx.stroke()
                    ctx.font = "bold 18px sans-serif"
                    ctx.textAlign = "center"
                    ctx.textBaseline = "middle"
                    ctx.fillStyle = "#a51f1a"
                    ctx.fillText("+", ix, iy)
                    ctx.fillText("*", ix + radius * scale, iy)
                    ctx.fillStyle = "#805b00"
                    ctx.fillText("-", rx, ry)
                    ctx.textAlign = "left"
                    ctx.textBaseline = "alphabetic"
                }

                const wx = px(windStartX), wy = py(windStartY)
                const ex = px(windStartX + scene.windX), ey = py(windStartY + scene.windY)

                ctx.beginPath()
                ctx.moveTo(wx, wy)
                ctx.lineTo(ex, ey)
                ctx.strokeStyle = "#1878a8"
                ctx.lineWidth = 2.5
                ctx.stroke()

                const angle = Math.atan2(ey - wy, ex - wx)

                ctx.beginPath()
                ctx.moveTo(ex, ey)
                ctx.lineTo(ex - 8 * Math.cos(angle - Math.PI / 6), ey - 8 * Math.sin(angle - Math.PI / 6))
                ctx.lineTo(ex - 8 * Math.cos(angle + Math.PI / 6), ey - 8 * Math.sin(angle + Math.PI / 6))
                ctx.closePath()
                ctx.fillStyle = "#1878a8"
                ctx.fill()
                ctx.fillText("Вітер", ex + 7, ey - 5)
            }

        }

        Flow {
            width: parent.width
            spacing: 10

            Repeater {
                model: [
                    { name: "PERSONNEL", symbol: "•" },
                    { name: "LOGISTICS", symbol: "•" },
                    { name: "APC", symbol: "•" },
                    { name: "TANK", symbol: "•" },
                    { name: "RADAR", symbol: "•" }
                ]

                delegate: Label {
                    required property var modelData
                    text: modelData.symbol + " " + modelData.name
                    color: scene.colorFor(modelData.name)
                }
            }
            
            Label {
                text: " + Влучання   * Радіус   - Скид "
                color: "#9b3430"
            }
        }

        Label {
            width: parent.width
            text: "Вітер: X " + scene.windX.toFixed(1) + ", Y "
                  + scene.windY.toFixed(1) + " м/с"
                  + (scene.result && scene.result.weapon
                     ? " · Боєприпас: " + scene.result.weapon + ", радіус: "
                       + Number(scene.result.radius).toFixed(1) + " м"
                     : "")
            wrapMode: Text.Wrap
        }
    }

    onWindXChanged: canvas.requestPaint()
    onWindYChanged: canvas.requestPaint()
    onResultChanged: canvas.requestPaint()
    onTargetsChanged: canvas.requestPaint()
    onDraftTargetChanged: canvas.requestPaint()
}
