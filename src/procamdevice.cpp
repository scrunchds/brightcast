#include "procamdevice.h"

ProCamDevice::ProCamDevice(QObject *parent)
    : QObject(parent)
{
    connect(&m_hid, &PixyHidManager::availableChanged, this, &ProCamDevice::nativeAvailableChanged);
    connect(&m_hid, &PixyHidManager::nativeTrackingChanged, this, &ProCamDevice::nativeTrackingChanged);
    connect(&m_hid, &PixyHidManager::nativePrivacyChanged, this, &ProCamDevice::nativePrivacyChanged);
    connect(&m_hid, &PixyHidManager::nativeGestureChanged, this, &ProCamDevice::nativeGestureChanged);
    connect(&m_hid, &PixyHidManager::nativeAudioModeChanged, this, &ProCamDevice::nativeAudioModeChanged);
    connect(&m_hid, &PixyHidManager::nativeFlipChanged, this, &ProCamDevice::nativeFlipChanged);
}

void ProCamDevice::refresh()
{
    m_hid.refresh();
}

bool ProCamDevice::setNativeTracking(bool enabled)
{
    return m_hid.setNativeTracking(enabled);
}

bool ProCamDevice::setNativePrivacy(bool enabled)
{
    return m_hid.setNativePrivacy(enabled);
}

bool ProCamDevice::setNativeGesture(bool enabled)
{
    return m_hid.setNativeGesture(enabled);
}

bool ProCamDevice::setNativeAudioMode(const QString &mode)
{
    return m_hid.setNativeAudioMode(mode);
}

bool ProCamDevice::setNativeFlipHorizontal(bool enabled)
{
    return m_hid.setNativeFlipHorizontal(enabled);
}

bool ProCamDevice::setNativeFlipVertical(bool enabled)
{
    return m_hid.setNativeFlipVertical(enabled);
}

bool ProCamDevice::saveNativePreset(int slot)
{
    return m_hid.saveNativePreset(slot);
}

bool ProCamDevice::loadNativePreset(int slot)
{
    return m_hid.loadNativePreset(slot);
}

bool ProCamDevice::nativePtzJog(int axis, float delta)
{
    return m_hid.nativePtzJog(axis, delta);
}

bool ProCamDevice::nativePtzVector(float x, float y, float z)
{
    return m_hid.nativePtzVector(x, y, z);
}

bool ProCamDevice::setNativeFocusMetering(int mode, int x, int y)
{
    return m_hid.setNativeFocusMetering(mode, x, y);
}

QVariantMap ProCamDevice::queryState() const
{
    return m_hid.queryState();
}
