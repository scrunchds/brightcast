#pragma once

#include <QObject>
#include <QFile>
#include <QTimer>
#include <QVariantMap>

// PIXY (EMEET) camera HID control interface.
//
// The PIXY exposes two control surfaces:
//   1. UVC (standard) — pan/tilt/zoom/focus via v4l2-ctl (already handled by
//      the v4l2 controls path in Backend).
//   2. HID (proprietary) — tracking, privacy, gesture, audio mode, PTZ
//      presets, flip, and PTZ jog via /dev/hidrawN.
//
// Reverse-engineered protocol reference: docs/pixy-protocol-notes.md
// (original summary; protocol facts from the public PIXY research projects
// cited there). HID reports are
// 32 bytes, report ID 0x09, framed as 09 GG AA BB CC LL 00 LL ... with a
// ~200 ms gap between the config report and the commit report.

class PixyHidManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool nativeTracking READ nativeTracking NOTIFY nativeTrackingChanged)
    Q_PROPERTY(bool nativePrivacy READ nativePrivacy NOTIFY nativePrivacyChanged)
    Q_PROPERTY(bool nativeGesture READ nativeGesture NOTIFY nativeGestureChanged)
    Q_PROPERTY(QString nativeAudioMode READ nativeAudioMode NOTIFY nativeAudioModeChanged)
    Q_PROPERTY(bool nativeFlipHorizontal READ nativeFlipHorizontal NOTIFY nativeFlipChanged)
    Q_PROPERTY(bool nativeFlipVertical READ nativeFlipVertical NOTIFY nativeFlipChanged)

public:
    explicit PixyHidManager(QObject *parent = nullptr);
    ~PixyHidManager() override;

    bool available() const { return !m_devicePath.isEmpty(); }
    bool nativeTracking() const;
    bool nativePrivacy() const;
    bool nativeGesture() const;
    QString nativeAudioMode() const;
    bool nativeFlipHorizontal() const;
    bool nativeFlipVertical() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool setNativeTracking(bool enabled);
    Q_INVOKABLE bool setNativePrivacy(bool enabled);
    Q_INVOKABLE bool setNativeGesture(bool enabled);
    Q_INVOKABLE bool setNativeAudioMode(const QString &mode);
    Q_INVOKABLE bool setNativeFlipHorizontal(bool enabled);
    Q_INVOKABLE bool setNativeFlipVertical(bool enabled);
    Q_INVOKABLE bool saveNativePreset(int slot);
    Q_INVOKABLE bool loadNativePreset(int slot);
    Q_INVOKABLE bool nativePtzJog(int axis, float delta);
    Q_INVOKABLE bool nativePtzVector(float x, float y, float z);
    Q_INVOKABLE bool setNativeFocusMetering(int mode, int x, int y);
    Q_INVOKABLE QVariantMap queryState() const;

signals:
    void availableChanged();
    void nativeTrackingChanged();
    void nativePrivacyChanged();
    void nativeGestureChanged();
    void nativeAudioModeChanged();
    void nativeFlipChanged();

private:
    bool openDevice();
    void closeDevice();
    bool sendCommand(const QByteArray &report);
    bool sendAndCommit(const QByteArray &configReport, const QByteArray &commitReport);
    QByteArray readResponse(int timeoutMs = 200);
    QVariantMap decodeResponse(const QByteArray &response) const;
    void setDevicePath(const QString &path);

    QString m_devicePath;
    QFile m_device;
    bool m_nativeTracking = false;
    bool m_nativePrivacy = false;
    bool m_nativeGesture = false;
    QString m_nativeAudioMode = "original";
    bool m_nativeFlipHorizontal = false;
    bool m_nativeFlipVertical = false;
};
