#pragma once

#include "ai/tracker.h"
#include "filter.h"
#include "brightcastdevice.h"
#include "scene.h"

#include <QAudioDevice>
#include <QAudioInput>
#include <QCamera>
#include <QCameraDevice>
#include <QElapsedTimer>
#include <QImage>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaRecorder>
#include <QProcess>
#include <QQuickImageProvider>
#include <QRectF>
#include <QTimer>
#include <QUrl>
#include <QVideoSink>

class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList videoDevices READ videoDevices NOTIFY devicesChanged)
    Q_PROPERTY(QStringList audioDevices READ audioDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList cameraFormats READ cameraFormats NOTIFY cameraFormatsChanged)
    Q_PROPERTY(QString currentFormat READ currentFormat WRITE setCurrentFormat NOTIFY cameraFormatsChanged)
    Q_PROPERTY(QString currentVideoDevice READ currentVideoDevice WRITE setCurrentVideoDevice NOTIFY currentDevicesChanged)
    Q_PROPERTY(QString currentAudioDevice READ currentAudioDevice WRITE setCurrentAudioDevice NOTIFY currentDevicesChanged)
    Q_PROPERTY(QString previewFrame READ previewFrame NOTIFY frameReadyUrlChanged)
    Q_PROPERTY(bool recording READ recording NOTIFY recordingStateChanged)
    Q_PROPERTY(bool streaming READ streaming NOTIFY streamingStateChanged)
    Q_PROPERTY(SceneModel* scenes READ scenes CONSTANT)
    Q_PROPERTY(QString currentScene READ currentScene WRITE switchScene NOTIFY sceneChanged)
    Q_PROPERTY(int aiTrackingMode READ aiTrackingMode WRITE setAITracking NOTIFY aiTrackingChanged)
    Q_PROPERTY(QVariantMap trackingResult READ trackingResult NOTIFY trackingResultChanged)
    Q_PROPERTY(bool gestureTrackingActive READ gestureTrackingActive NOTIFY gestureTrackingActiveChanged)
    Q_PROPERTY(bool privateMode READ privateMode WRITE setPrivateMode NOTIFY privateModeChanged)
    Q_PROPERTY(QVariantMap ptzState READ ptzState NOTIFY ptzStateChanged)
    Q_PROPERTY(double digitalZoom READ digitalZoom WRITE setDigitalZoom NOTIFY digitalZoomChanged)
    Q_PROPERTY(QString zoomWarning READ zoomWarning NOTIFY zoomWarningChanged)
    Q_PROPERTY(QVariantList ptzPresets READ ptzPresets NOTIFY ptzPresetsChanged)
    Q_PROPERTY(QVariantList cameraControls READ cameraControls NOTIFY cameraControlsChanged)
    Q_PROPERTY(bool screenRecording READ screenRecording NOTIFY screenRecordingChanged)
    Q_PROPERTY(bool virtualCameraAvailable READ virtualCameraAvailable NOTIFY virtualCameraChanged)
    Q_PROPERTY(bool virtualCameraActive READ virtualCameraActive NOTIFY virtualCameraChanged)
    Q_PROPERTY(QString micMode READ micMode WRITE setMicMode NOTIFY micModeChanged)
    Q_PROPERTY(QString focusArea READ focusArea WRITE setFocusArea NOTIFY focusAreaChanged)
    Q_PROPERTY(QString virtualCameraSize READ virtualCameraSize WRITE setVirtualCameraSize NOTIFY virtualCameraChanged)
    Q_PROPERTY(double audioVolume READ audioVolume WRITE setAudioVolume NOTIFY audioVolumeChanged)
    Q_PROPERTY(bool audioMuted READ audioMuted WRITE setAudioMuted NOTIFY audioMutedChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(BrightcastDevice* cameraDevice READ cameraDevice CONSTANT)
public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;

    QStringList videoDevices() const;
    QStringList audioDevices() const;
    QString currentVideoDevice() const;
    void setCurrentVideoDevice(const QString &device);
    QString currentAudioDevice() const;
    void setCurrentAudioDevice(const QString &device);
    QVariantList cameraFormats() const;
    QString currentFormat() const;
    void setCurrentFormat(const QString &format);
    QString previewFrame() const;
    bool recording() const;
    bool streaming() const;
    SceneModel *scenes();
    QString currentScene() const;
    int aiTrackingMode() const;
    QVariantMap trackingResult() const;
    bool gestureTrackingActive() const;
    bool privateMode() const;
    QVariantMap ptzState() const;
    double digitalZoom() const;
    QString zoomWarning() const;
    QVariantList ptzPresets() const;
    QVariantList cameraControls() const;
    bool screenRecording() const;
    bool virtualCameraAvailable() const;
    bool virtualCameraActive() const;
    QString micMode() const;
    void setMicMode(const QString &mode);
    QString focusArea() const;
    void setFocusArea(const QString &area);
    void setFocusRect(const QRectF &rect);
    QString virtualCameraSize() const;
    void setVirtualCameraSize(const QString &size);
    double audioVolume() const;
    void setAudioVolume(double volume);
    bool audioMuted() const;
    void setAudioMuted(bool muted);
    QString status() const;
    QImage currentImage() const;
    BrightcastDevice *cameraDevice() const { return m_cameraDevice; }

    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE bool startPreview();
    Q_INVOKABLE void stopPreview();
    Q_INVOKABLE bool startRecording(const QString &path);
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE bool startStream(const QString &url, const QString &key);
    Q_INVOKABLE void stopStream();
    Q_INVOKABLE bool switchScene(const QString &id);
    Q_INVOKABLE QString addScene(const QString &name);
    Q_INVOKABLE bool removeScene(const QString &id);
    Q_INVOKABLE bool setFilter(const QString &id, const QVariantMap &params);
    Q_INVOKABLE bool setLUT(const QString &path);
    Q_INVOKABLE void setAITracking(int mode);
    Q_INVOKABLE void setPrivateMode(bool enabled);
    Q_INVOKABLE void refreshPTZ();
    Q_INVOKABLE bool setPTZ(int pan, int tilt, int zoom);
    Q_INVOKABLE bool setPTZZoom(int zoom);
    Q_INVOKABLE bool adjustPTZ(int panDelta, int tiltDelta, int zoomDelta);
    Q_INVOKABLE bool resetPTZ();
    Q_INVOKABLE void setDigitalZoom(double zoom);
    Q_INVOKABLE bool savePtzPreset(const QString &name);
    Q_INVOKABLE bool recallPtzPreset(int index);
    Q_INVOKABLE bool removePtzPreset(int index);
    Q_INVOKABLE void refreshCameraControls();
    Q_INVOKABLE bool setCameraControl(const QString &id, int value);
    Q_INVOKABLE bool resetCameraControls();
    Q_INVOKABLE bool startScreenRecording(const QString &path);
    Q_INVOKABLE void stopScreenRecording();
    Q_INVOKABLE QString captureScreenshot(const QString &path = QString());
    Q_INVOKABLE void setVirtualCamera(bool active);
    Q_INVOKABLE void setFocusPoint(qreal x, qreal y);
    Q_INVOKABLE QVariantMap check() const;

signals:
    void devicesChanged();
    void currentDevicesChanged();
    void cameraFormatsChanged();
    void frameReady(const QImage &image);
    void frameReadyUrlChanged();
    void recordingStateChanged();
    void streamingStateChanged();
    void sceneChanged();
    void aiTrackingChanged();
    void trackingResultChanged();
    void gestureTrackingActiveChanged();
    void privateModeChanged();
    void ptzStateChanged();
    void digitalZoomChanged();
    void zoomWarningChanged();
    void ptzPresetsChanged();
    void cameraControlsChanged();
    void screenRecordingChanged();
    void virtualCameraChanged();
    void micModeChanged();
    void focusAreaChanged();
    void audioVolumeChanged();
    void audioMutedChanged();
    void statusChanged();
    void error(const QString &message);

private slots:
    void onFrameChanged(const QVideoFrame &frame);

private:
    QCameraDevice cameraDeviceForName(const QString &name) const;
    QAudioDevice audioDeviceForName(const QString &name) const;
    void setStatus(const QString &status);
    void setError(const QString &message);
    QString defaultScreenshotPath() const;
    QString currentVideoDevicePath() const;
    QVariantMap queryPtzState() const;
    QVariantList queryCameraControls() const;
    bool setV4l2Control(const QString &control, int value);
    int snapControl(const QString &key, int value) const;
    int snapControlValue(const QVariantMap &control, int value) const;
    QImage applyDigitalZoom(const QImage &image) const;
    bool hardwareZoomAvailable() const;
    QImage applyFocusArea(const QImage &image) const;
    QImage letterboxForVirtualCamera(const QImage &image, const QSize &target) const;
    QSize virtualCameraTargetSize() const;
    void setZoomWarning(const QString &warning);
    void savePtzPresets() const;
    void refreshVirtualCamera();
    QString virtualCameraDevicePath() const;
    void updateVirtualCamera(const QImage &image);
    QString micFilterArgs() const;

    QMediaDevices m_devices;
    QStringList m_videoDevices;
    QStringList m_audioDevices;
    QString m_currentVideoDevice;
    QString m_currentAudioDevice;
    QString m_currentFormat;
    QScopedPointer<QCamera> m_camera;
    QScopedPointer<QAudioInput> m_audioInput;
    QMediaCaptureSession m_captureSession;
    QVideoSink m_videoSink;
    QMediaRecorder m_recorder;
    QProcess m_streamProcess;
    QImage m_currentImage;
    int m_frameRevision = 0;
    bool m_recording = false;
    bool m_privateMode = false;
    bool m_streaming = false;
    SceneModel m_scenes;
    QString m_currentScene;
    FilterRegistry m_filters;
    QVariantMap m_filterParams;
    AITracker m_tracker;
    int m_aiMode = 0;
    BrightcastDevice *m_cameraDevice = nullptr;
    QVariantMap m_trackingResult;
    bool m_gestureTrackingActive = true;
    QElapsedTimer m_gestureCooldown;
    double m_digitalZoom = 1.0;
    QString m_zoomWarning;
    QVariantList m_ptzPresets;
    QVariantList m_cameraControls;
    QProcess m_screenRecorder;
    bool m_screenRecording = false;
    QProcess m_virtualCameraProcess;
    QString m_virtualCameraDevice;
    bool m_virtualCameraActive = false;
    QSize m_virtualCameraSize;
    QString m_micMode = "original";
    QString m_focusArea = "off";
    QRectF m_focusRect;
    QString m_virtualCameraSizeSetting = "1280x720";
    double m_audioVolume = 1.0;
    bool m_audioMuted = false;
    QElapsedTimer m_gestureHoldTimer;
    bool m_gestureHoldActive = false;
    bool m_gestureToggleArmed = true;
    QVariantMap m_ptzState;
    QString m_status;
};

class PreviewImageProvider : public QQuickImageProvider
{
public:
    explicit PreviewImageProvider(Backend *backend);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
private:
    Backend *m_backend = nullptr;
};
