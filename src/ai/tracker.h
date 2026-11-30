#pragma once

#include <QImage>
#include <QObject>
#include <QRectF>
#include <QVariantList>
#include <QVariantMap>
#include <QVideoFrame>

struct TrackingResult
{
    QRectF bbox;
    QVariantList landmarks;
    QString gesture;
    double confidence = 0.0;
    bool valid = false;
};

class AITracker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(double confidenceThreshold READ confidenceThreshold WRITE setConfidenceThreshold NOTIFY confidenceThresholdChanged)
    Q_PROPERTY(QVariantMap lastResult READ lastResult NOTIFY trackingResultChanged)
public:
    enum Mode { Off = 0, FaceAutoFrame = 1, BodyAutoFrame = 2, GestureControl = 3 };
    Q_ENUM(Mode)

    explicit AITracker(QObject *parent = nullptr);
    int mode() const;
    void setMode(int mode);
    double confidenceThreshold() const;
    void setConfidenceThreshold(double threshold);
    QVariantMap lastResult() const;

    Q_INVOKABLE QVariantMap processImage(const QImage &image);
    TrackingResult processFrame(const QVideoFrame &frame);
    static QVariantMap toMap(const TrackingResult &result);
    Q_INVOKABLE bool modelsAvailable() const;
    Q_INVOKABLE QString modelDirectory() const;

signals:
    void modeChanged();
    void confidenceThresholdChanged();
    void trackingResultChanged(const QVariantMap &result);

private:
    TrackingResult detectBrightSubject(const QImage &image) const;
    int m_mode = Off;
    double m_confidenceThreshold = 0.35;
    TrackingResult m_last;
};
