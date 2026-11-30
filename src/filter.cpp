#include "filter.h"

#include <QPainter>
#include <QtMath>

Filter::Filter(QString id, QString name, QObject *parent)
    : QObject(parent), m_id(std::move(id)), m_name(std::move(name))
{
}

QString Filter::id() const { return m_id; }
QString Filter::name() const { return m_name; }
QVariantMap Filter::parameters() const { return m_parameters; }

void Filter::setParameters(const QVariantMap &parameters)
{
    if (m_parameters == parameters)
        return;
    m_parameters = parameters;
    emit parametersChanged();
}

QImage Filter::apply(const QImage &image) const
{
    return image;
}

FilterRegistry::FilterRegistry(QObject *parent)
    : QObject(parent)
{
}

QStringList FilterRegistry::availableFilters() const
{
    return {"brightness", "contrast", "saturation", "sharpen", "blur", "chromaKey", "smooth", "whiteboard", "watermark", "lut"};
}

QVariantMap FilterRegistry::defaultsFor(const QString &id) const
{
    if (id == "brightness") return {{"amount", 0}};
    if (id == "contrast") return {{"amount", 1.0}};
    if (id == "saturation") return {{"amount", 1.0}};
    if (id == "chromaKey") return {{"color", QColor(Qt::green).name()}, {"threshold", 0.2}};
    if (id == "smooth") return {{"amount", 0.0}};
    if (id == "whiteboard") return {{"amount", 0.0}};
    if (id == "watermark") return {{"path", QString()}, {"opacity", 0.35}, {"corner", "bottom-right"}, {"scale", 0.18}};
    if (id == "lut") return {{"path", QString()}};
    return {{"amount", 0.0}};
}

QImage FilterRegistry::applyAll(const QImage &image, const QVariantMap &filterParameters) const
{
    if (image.isNull() || filterParameters.isEmpty())
        return image;

    QImage out = image.convertToFormat(QImage::Format_ARGB32);
    const int brightness = filterParameters.value("brightness").toMap().value("amount", 0).toInt();
    const double contrast = filterParameters.value("contrast").toMap().value("amount", 1.0).toDouble();
    const double saturation = filterParameters.value("saturation").toMap().value("amount", 1.0).toDouble();
    const double smooth = filterParameters.value("smooth").toMap().value("amount", 0.0).toDouble();

    const bool toneAdjust = brightness != 0 || !qFuzzyCompare(contrast, 1.0) || !qFuzzyCompare(saturation, 1.0);
    const bool smoothing = smooth > 0.0;
    const bool whiteboardMode = filterParameters.value("whiteboard").toMap().value("amount", 0.0).toDouble() > 0.0;
    if (!toneAdjust && !smoothing && !whiteboardMode)
        return out;

    if (toneAdjust) {
        for (int y = 0; y < out.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < out.width(); ++x) {
                QColor c = QColor::fromRgb(line[x]);
                int h = 0, s = 0, v = 0;
                c.getHsv(&h, &s, &v);
                s = qBound(0, int(s * saturation), 255);
                c.setHsv(h, s, v);
                auto adjust = [&](int channel) {
                    const double centered = (channel - 127.5) * contrast + 127.5 + brightness;
                    return qBound(0, int(centered), 255);
                };
                line[x] = qRgba(adjust(c.red()), adjust(c.green()), adjust(c.blue()), qAlpha(line[x]));
            }
        }
    }

    // Beauty / skin smoothing: blend in a heavily low-passed copy of the
    // frame. Cheap and CPU-friendly; strength follows the slider 0..1.
    if (smoothing) {
        const QSize smallSize(qMax(1, out.width() / 12), qMax(1, out.height() / 12));
        QImage blurred = out.scaled(smallSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .scaled(out.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QPainter painter(&out);
        painter.setOpacity(qBound(0.0, smooth, 1.0));
        painter.drawImage(0, 0, blurred);
        painter.end();
    }

    // Watermark: composite a PNG/JPG logo onto a corner. Applied last so it
    // sits on top of tone/smoothing/whiteboard changes.
    const QVariantMap watermark = filterParameters.value("watermark").toMap();
    const QString watermarkPath = watermark.value("path").toString();
    if (!watermarkPath.isEmpty()) {
        QImage logo(watermarkPath);
        if (!logo.isNull()) {
            const double scale = qBound(0.02, watermark.value("scale", 0.18).toDouble(), 1.0);
            const double opacity = qBound(0.05, watermark.value("opacity", 0.35).toDouble(), 1.0);
            const QSize logoSize = logo.size().scaled(out.width() * scale, out.height() * scale, Qt::KeepAspectRatio);
            const QString corner = watermark.value("corner", "bottom-right").toString();
            int x = qMax(0, (out.width() - logoSize.width()) / 2);
            int y = qMax(0, (out.height() - logoSize.height()) / 2);
            if (corner.contains("left"))
                x = qMax(8, out.width() / 50);
            else if (corner.contains("right"))
                x = qMax(8, out.width() - logoSize.width() - out.width() / 50);
            if (corner.contains("top"))
                y = qMax(8, out.height() / 50);
            else if (corner.contains("bottom"))
                y = qMax(8, out.height() - logoSize.height() - out.height() / 50);
            QPainter painter(&out);
            painter.setOpacity(opacity);
            painter.drawImage(QRect(QPoint(x, y), logoSize), logo);
            painter.end();
        }
    }

    // Whiteboard mode: gray out the scene, stretch the histogram so markers
    // keep their contrast and the board goes near-white (EMEET Studio-style
    // transparency enhance, implemented locally).
    const double whiteboard = filterParameters.value("whiteboard").toMap().value("amount", 0.0).toDouble();
    if (whiteboardMode) {
        QImage enhanced(out.size(), QImage::Format_ARGB32);
        int minV = 255, maxV = 0;
        for (int y = 0; y < out.height(); y += 2) {
            const QRgb *line = reinterpret_cast<const QRgb *>(out.constScanLine(y));
            for (int x = 0; x < out.width(); x += 2) {
                const int v = qGray(line[x]);
                minV = qMin(minV, v);
                maxV = qMax(maxV, v);
            }
        }
        if (maxV <= minV)
            maxV = qMin(255, minV + 1);
        const double scale = 255.0 / (maxV - minV);
        for (int y = 0; y < out.height(); ++y) {
            const QRgb *src = reinterpret_cast<const QRgb *>(out.constScanLine(y));
            QRgb *dst = reinterpret_cast<QRgb *>(enhanced.scanLine(y));
            for (int x = 0; x < out.width(); ++x) {
                const int v = qBound(0, int((qGray(src[x]) - minV) * scale), 255);
                dst[x] = qRgba(v, v, v, qAlpha(src[x]));
            }
        }
        QPainter painter(&out);
        painter.setOpacity(qBound(0.0, whiteboard, 1.0));
        painter.drawImage(0, 0, enhanced);
        painter.end();
    }
    return out;
}
