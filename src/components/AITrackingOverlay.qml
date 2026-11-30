import QtQuick

Canvas {
    id: canvas
    property var result: ({valid: false})
    property size sourceSize: Qt.size(width, height)
    onResultChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        if (!result || !result.valid) return
        var sx = width / Math.max(1, result.width + result.x * 2)
        var sy = height / Math.max(1, result.height + result.y * 2)
        var scale = Math.min(width / 1280, height / 720)
        var x = result.x * scale + (width - 1280 * scale) / 2
        var y = result.y * scale + (height - 720 * scale) / 2
        var w = result.width * scale
        var h = result.height * scale
        ctx.strokeStyle = theme.accent
        ctx.lineWidth = 3
        ctx.strokeRect(x, y, w, h)
        ctx.fillStyle = theme.accent
        ctx.font = "14px sans-serif"
        ctx.fillText(Math.round(result.confidence * 100) + "% " + (result.gesture || "tracking"), x + 8, Math.max(18, y - 8))
        if (result.landmarks) {
            for (var i = 0; i < result.landmarks.length; ++i) {
                var p = result.landmarks[i]
                ctx.beginPath(); ctx.arc(p.x * scale + (width - 1280 * scale) / 2, p.y * scale + (height - 720 * scale) / 2, 4, 0, Math.PI * 2); ctx.fill()
            }
        }
    }
}
