#include "tracker.h"

#include <QDir>
#include <QGuiApplication>
#include <QStandardPaths>

AITracker::AITracker(QObject *parent)
    : QObject(parent)
{
}

int AITracker::mode() const { return m_mode; }

void AITracker::setMode(int mode)
{
    mode = qBound(0, mode, 3);
    if (m_mode == mode)
        return;
    m_mode = mode;
    emit modeChanged();
}

double AITracker::confidenceThreshold() const { return m_confidenceThreshold; }

void AITracker::setConfidenceThreshold(double threshold)
{
    threshold = qBound(0.0, threshold, 1.0);
    if (qFuzzyCompare(m_confidenceThreshold, threshold))
        return;
    m_confidenceThreshold = threshold;
    emit confidenceThresholdChanged();
}

QVariantMap AITracker::lastResult() const
{
    return toMap(m_last);
}

QVariantMap AITracker::processImage(const QImage &image)
{
    m_last = m_mode == Off ? TrackingResult{} : detectBrightSubject(image);
    const QVariantMap map = toMap(m_last);
    emit trackingResultChanged(map);
    return map;
}

TrackingResult AITracker::processFrame(const QVideoFrame &frame)
{
    if (!frame.isValid() || m_mode == Off) {
        m_last = {};
    } else {
        m_last = detectBrightSubject(frame.toImage());
    }
    emit trackingResultChanged(toMap(m_last));
    return m_last;
}

QVariantMap AITracker::toMap(const TrackingResult &result)
{
    return {
        {"valid", result.valid},
        {"x", result.bbox.x()},
        {"y", result.bbox.y()},
        {"width", result.bbox.width()},
        {"height", result.bbox.height()},
        {"confidence", result.confidence},
        {"gesture", result.gesture},
        {"landmarks", result.landmarks}
    };
}

bool AITracker::modelsAvailable() const
{
    const QDir dir(modelDirectory());
    return dir.exists("face.onnx") && dir.exists("pose.onnx") && dir.exists("gesture.onnx");
}

QString AITracker::modelDirectory() const
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return data + "/models";
}

TrackingResult AITracker::detectBrightSubject(const QImage &source) const
{
    TrackingResult result;
    if (source.isNull())
        return result;

    const QImage image = source.convertToFormat(QImage::Format_RGB32).scaled(160, 90, Qt::KeepAspectRatio, Qt::FastTransformation);
    int minX = image.width(), minY = image.height(), maxX = -1, maxY = -1, count = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QColor c(line[x]);
            const int luma = qRound(0.2126 * c.red() + 0.7152 * c.green() + 0.0722 * c.blue());
            if (luma > 115 && c.red() > c.blue() * 0.85) {
                minX = qMin(minX, x); minY = qMin(minY, y); maxX = qMax(maxX, x); maxY = qMax(maxY, y); ++count;
            }
        }
    }

    const double coverage = double(count) / double(qMax(1, image.width() * image.height()));
    if (count < 20 || coverage < 0.01)
        return result;

    result.valid = true;
    result.confidence = qBound(0.0, coverage * 8.0, 0.92);
    if (result.confidence < m_confidenceThreshold) {
        result.valid = false;
        return result;
    }

    const double sx = double(source.width()) / image.width();
    const double sy = double(source.height()) / image.height();
    result.bbox = QRectF(minX * sx, minY * sy, (maxX - minX + 1) * sx, (maxY - minY + 1) * sy);
    result.landmarks = {
        QVariantMap{{"x", result.bbox.center().x()}, {"y", result.bbox.top() + result.bbox.height() * 0.35}},
        QVariantMap{{"x", result.bbox.left() + result.bbox.width() * 0.35}, {"y", result.bbox.top() + result.bbox.height() * 0.42}},
        QVariantMap{{"x", result.bbox.left() + result.bbox.width() * 0.65}, {"y", result.bbox.top() + result.bbox.height() * 0.42}}
    };
    result.gesture = m_mode == GestureControl ? QStringLiteral("open-palm-toggle") : QString();
    return result;
}
