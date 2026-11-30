#include "filter.h"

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
    return {"brightness", "contrast", "saturation", "sharpen", "blur", "chromaKey", "lut"};
}

QVariantMap FilterRegistry::defaultsFor(const QString &id) const
{
    if (id == "brightness") return {{"amount", 0}};
    if (id == "contrast") return {{"amount", 1.0}};
    if (id == "saturation") return {{"amount", 1.0}};
    if (id == "chromaKey") return {{"color", QColor(Qt::green).name()}, {"threshold", 0.2}};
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

    if (brightness == 0 && qFuzzyCompare(contrast, 1.0) && qFuzzyCompare(saturation, 1.0))
        return out;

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
    return out;
}
