#include "brightcastdevice.h"

BrightcastDevice::BrightcastDevice(QObject *parent)
    : QObject(parent)
{
    connect(&m_hid, &PixyHidManager::availableChanged, this, &BrightcastDevice::nativeAvailableChanged);
    connect(&m_hid, &PixyHidManager::nativeTrackingChanged, this, &BrightcastDevice::nativeTrackingChanged);
    connect(&m_hid, &PixyHidManager::nativePrivacyChanged, this, &BrightcastDevice::nativePrivacyChanged);
    connect(&m_hid, &PixyHidManager::nativeGestureChanged, this, &BrightcastDevice::nativeGestureChanged);
    connect(&m_hid, &PixyHidManager::nativeAudioModeChanged, this, &BrightcastDevice::nativeAudioModeChanged);
    connect(&m_hid, &PixyHidManager::nativeFlipChanged, this, &BrightcastDevice::nativeFlipChanged);
}

void BrightcastDevice::refresh()
{
    m_hid.refresh();
}

bool BrightcastDevice::setNativeTracking(bool enabled)
{
    return m_hid.setNativeTracking(enabled);
}

bool BrightcastDevice::setNativePrivacy(bool enabled)
{
    return m_hid.setNativePrivacy(enabled);
}

bool BrightcastDevice::setNativeGesture(bool enabled)
{
    return m_hid.setNativeGesture(enabled);
}

bool BrightcastDevice::setNativeAudioMode(const QString &mode)
{
    return m_hid.setNativeAudioMode(mode);
}

bool BrightcastDevice::setNativeFlipHorizontal(bool enabled)
{
    return m_hid.setNativeFlipHorizontal(enabled);
}

bool BrightcastDevice::setNativeFlipVertical(bool enabled)
{
    return m_hid.setNativeFlipVertical(enabled);
}

bool BrightcastDevice::saveNativePreset(int slot)
{
    return m_hid.saveNativePreset(slot);
}

bool BrightcastDevice::loadNativePreset(int slot)
{
    return m_hid.loadNativePreset(slot);
}

bool BrightcastDevice::nativePtzJog(int axis, float delta)
{
    return m_hid.nativePtzJog(axis, delta);
}

bool BrightcastDevice::nativePtzVector(float x, float y, float z)
{
    return m_hid.nativePtzVector(x, y, z);
}

bool BrightcastDevice::setNativeFocusMetering(int mode, int x, int y)
{
    return m_hid.setNativeFocusMetering(mode, x, y);
}

QVariantMap BrightcastDevice::queryState() const
{
    return m_hid.queryState();
}
