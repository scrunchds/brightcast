#pragma once

#include "pixyhid.h"

#include <QObject>
#include <QVariantMap>

// High-level camera device facade.
//
// Wraps the PIXY HID manager and the standard UVC controls to give the UI a
// single surface for camera control. When the PIXY HID node is available,
// native (camera-side) tracking, privacy, gesture, audio DSP, focus metering,
// flip, and PTZ presets are preferred; otherwise the app falls back to the
// software paths implemented in Backend.

class BrightcastDevice : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool nativeAvailable READ nativeAvailable NOTIFY nativeAvailableChanged)
    Q_PROPERTY(bool nativeTracking READ nativeTracking NOTIFY nativeTrackingChanged)
    Q_PROPERTY(bool nativePrivacy READ nativePrivacy NOTIFY nativePrivacyChanged)
    Q_PROPERTY(bool nativeGesture READ nativeGesture NOTIFY nativeGestureChanged)
    Q_PROPERTY(QString nativeAudioMode READ nativeAudioMode NOTIFY nativeAudioModeChanged)
    Q_PROPERTY(bool nativeFlipHorizontal READ nativeFlipHorizontal NOTIFY nativeFlipChanged)
    Q_PROPERTY(bool nativeFlipVertical READ nativeFlipVertical NOTIFY nativeFlipChanged)

public:
    explicit BrightcastDevice(QObject *parent = nullptr);

    bool nativeAvailable() const { return m_hid.available(); }
    bool nativeTracking() const { return m_hid.nativeTracking(); }
    bool nativePrivacy() const { return m_hid.nativePrivacy(); }
    bool nativeGesture() const { return m_hid.nativeGesture(); }
    QString nativeAudioMode() const { return m_hid.nativeAudioMode(); }
    bool nativeFlipHorizontal() const { return m_hid.nativeFlipHorizontal(); }
    bool nativeFlipVertical() const { return m_hid.nativeFlipVertical(); }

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
    void nativeAvailableChanged();
    void nativeTrackingChanged();
    void nativePrivacyChanged();
    void nativeGestureChanged();
    void nativeAudioModeChanged();
    void nativeFlipChanged();

private:
    PixyHidManager m_hid;
};
