#include "pixyhid.h"

#include <QDir>
#include <QStandardPaths>
#include <QThread>

#include <cstring>
#include <poll.h>

// PIXY HID protocol — reference: docs/emeet-pixy-hid-reference.md
//
// All reports are 32 bytes, report ID 0x09, framed as:
//   09 GG AA BB CC LL 00 LL ...
//   0: report ID  1: command group  2..3: command  4: 00
//   5: payload length  6: 00  7: repeated payload length  8..: payload
// Response matching masks the group byte with 0x1f.

namespace {
constexpr int kReportSize = 32;
constexpr uint8_t kReportId = 0x09;
constexpr uint8_t kGroupTracking = 0x01;
constexpr uint8_t kGroupAutoPrivacy = 0x02;
constexpr uint8_t kGroupPresets = 0x03;
constexpr uint8_t kGroupFeatures = 0x04;
constexpr uint8_t kGroupAudio = 0x05;
constexpr uint8_t kGroupJog = 0x63;

QByteArray frame(uint8_t group, uint8_t cmdA, uint8_t cmdB,
                 const QList<uint8_t> &payload)
{
    QByteArray report(kReportSize, 0x00);
    report[0] = kReportId;
    report[1] = group;
    report[2] = cmdA;
    report[3] = cmdB;
    report[4] = 0x00;
    report[5] = static_cast<uint8_t>(payload.size());
    report[6] = 0x00;
    report[7] = static_cast<uint8_t>(payload.size());
    for (int i = 0; i < payload.size(); ++i)
        report[8 + i] = static_cast<char>(payload[i]);
    return report;
}

QByteArray paddedShort(const QList<uint8_t> &bytes)
{
    QByteArray report(kReportSize, 0x00);
    for (int i = 0; i < bytes.size(); ++i)
        report[i] = static_cast<char>(bytes[i]);
    return report;
}

void appendFloat32(QList<uint8_t> &payload, float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    payload.append(static_cast<uint8_t>(bits & 0xff));
    payload.append(static_cast<uint8_t>((bits >> 8) & 0xff));
    payload.append(static_cast<uint8_t>((bits >> 16) & 0xff));
    payload.append(static_cast<uint8_t>((bits >> 24) & 0xff));
}

void appendUint32(QList<uint8_t> &payload, uint32_t value)
{
    payload.append(static_cast<uint8_t>(value & 0xff));
    payload.append(static_cast<uint8_t>((value >> 8) & 0xff));
    payload.append(static_cast<uint8_t>((value >> 16) & 0xff));
    payload.append(static_cast<uint8_t>((value >> 24) & 0xff));
}

QString hidrawName(const QString &device)
{
    QFile nameFile("/sys/class/hidraw/" + device.mid(5) + "/device/uevent");
    if (!nameFile.open(QIODevice::ReadOnly))
        return QString();
    const QString content = QString::fromUtf8(nameFile.readAll());
    for (const QString &line : content.split('\n')) {
        if (line.startsWith("HID_NAME="))
            return line.mid(9);
    }
    return QString();
}
} // namespace

PixyHidManager::PixyHidManager(QObject *parent)
    : QObject(parent)
{
}

PixyHidManager::~PixyHidManager()
{
    closeDevice();
}

void PixyHidManager::setDevicePath(const QString &path)
{
    if (m_devicePath == path)
        return;
    m_devicePath = path;
    emit availableChanged();
}

void PixyHidManager::refresh()
{
    const QDir hidrawDir("/sys/class/hidraw");
    for (const QString &entry : hidrawDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile idFile(hidrawDir.filePath(entry + "/device/uevent"));
        if (!idFile.open(QIODevice::ReadOnly))
            continue;
        const QString content = QString::fromUtf8(idFile.readAll());
        if (content.contains("0003:0000328F:000000C0")) {
            setDevicePath("/dev/" + entry);
            closeDevice();
            return;
        }
    }
    setDevicePath(QString());
}

bool PixyHidManager::openDevice()
{
    if (m_device.isOpen())
        return true;
    if (m_devicePath.isEmpty())
        return false;
    m_device.setFileName(m_devicePath);
    if (!m_device.open(QIODevice::ReadWrite)) {
        m_device.setFileName(QString());
        return false;
    }
    return true;
}

void PixyHidManager::closeDevice()
{
    if (m_device.isOpen())
        m_device.close();
}

bool PixyHidManager::sendCommand(const QByteArray &report)
{
    if (!openDevice())
        return false;
    return m_device.write(report) == report.size();
}

// Some commands need a ~200 ms gap between the config report and the commit
// report (see emeet-pixy-hid-reference.md cross-check on emeet-pixyd).
bool PixyHidManager::sendAndCommit(const QByteArray &configReport,
                                   const QByteArray &commitReport)
{
    if (!sendCommand(configReport))
        return false;
    QThread::msleep(200);
    return sendCommand(commitReport);
}

QByteArray PixyHidManager::readResponse(int timeoutMs)
{
    if (!m_device.isOpen())
        return {};
    // QFile::read on hidraw is a blocking syscall; poll the descriptor with
    // a deadline instead so an absent response can never wedge the caller.
    pollfd pfd{};
    pfd.fd = m_device.handle();
    pfd.events = POLLIN;
    if (::poll(&pfd, 1, timeoutMs) <= 0)
        return {};
    return m_device.read(kReportSize);
}

QVariantMap PixyHidManager::decodeResponse(const QByteArray &response) const
{
    if (response.size() < kReportSize)
        return {};
    QVariantMap map;
    map["group"] = response[1] & 0x1f;
    map["cmdA"] = static_cast<uint8_t>(response[2]);
    map["cmdB"] = static_cast<uint8_t>(response[3]);
    map["payloadLength"] = static_cast<uint8_t>(response[5]);
    map["raw"] = QString::fromLatin1(response.toHex());
    return map;
}

bool PixyHidManager::nativeTracking() const { return m_nativeTracking; }
bool PixyHidManager::nativePrivacy() const { return m_nativePrivacy; }
bool PixyHidManager::nativeGesture() const { return m_nativeGesture; }
QString PixyHidManager::nativeAudioMode() const { return m_nativeAudioMode; }
bool PixyHidManager::nativeFlipHorizontal() const { return m_nativeFlipHorizontal; }
bool PixyHidManager::nativeFlipVertical() const { return m_nativeFlipVertical; }

bool PixyHidManager::setNativeTracking(bool enabled)
{
    // Group 01: 00 = Standard, 01 = Tracking, 02 = Privacy.
    const uint8_t mode = enabled ? 0x01 : 0x00;
    if (!sendAndCommit(
            paddedShort({kReportId, kGroupTracking, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, mode}),
            paddedShort({kReportId, kGroupTracking, 0x01, 0x01})))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupTracking)
        return false;
    m_nativeTracking = enabled;
    if (enabled)
        m_nativePrivacy = false;
    else
        m_nativePrivacy = false;
    emit nativeTrackingChanged();
    emit nativePrivacyChanged();
    return true;
}

bool PixyHidManager::setNativePrivacy(bool enabled)
{
    // Group 01: 02 = Privacy.
    const uint8_t mode = enabled ? 0x02 : 0x00;
    if (!sendAndCommit(
            paddedShort({kReportId, kGroupTracking, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, mode}),
            paddedShort({kReportId, kGroupTracking, 0x01, 0x01})))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupTracking)
        return false;
    m_nativePrivacy = enabled;
    if (enabled) {
        m_nativeTracking = false;
    }
    emit nativeTrackingChanged();
    emit nativePrivacyChanged();
    return true;
}

bool PixyHidManager::setNativeGesture(bool enabled)
{
    // Group 04: 09 04 02 00 00 02 00 02 02 XX then commit 09 04 02 01 00 01 00 01 02.
    const uint8_t mode = enabled ? 0x01 : 0x00;
    if (!sendAndCommit(
            paddedShort({kReportId, kGroupFeatures, 0x02, 0x00, 0x00, 0x02, 0x00, 0x02, 0x02, mode}),
            paddedShort({kReportId, kGroupFeatures, 0x02, 0x01, 0x00, 0x01, 0x00, 0x01, 0x02})))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupFeatures)
        return false;
    m_nativeGesture = enabled;
    emit nativeGestureChanged();
    return true;
}

bool PixyHidManager::setNativeAudioMode(const QString &mode)
{
    // Group 05: 01 = NC, 02 = Live, 03 = Original.
    uint8_t value = 0x03;
    if (mode == "noise-cancel")
        value = 0x01;
    else if (mode == "live")
        value = 0x02;
    else if (mode == "original")
        value = 0x03;
    else
        return false;
    if (!sendAndCommit(
            paddedShort({kReportId, kGroupAudio, 0x00, 0x03, 0x00, 0x01, 0x00, 0x01, value}),
            paddedShort({kReportId, kGroupAudio, 0x00, 0x04})))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupAudio)
        return false;
    m_nativeAudioMode = mode;
    emit nativeAudioModeChanged();
    return true;
}

bool PixyHidManager::setNativeFlipHorizontal(bool enabled)
{
    // Group 04 feature toggle: FF=01 horizontal, FF=02 vertical, FF=04 auto-rotate.
    return sendAndCommit(
        paddedShort({kReportId, kGroupFeatures, 0x00, 0x08, 0x00, 0x02, 0x00, 0x02, 0x01, enabled ? 0x01 : 0x00}),
        paddedShort({kReportId, kGroupFeatures, 0x00, 0x07, 0x00, 0x01, 0x00, 0x01, 0x01}));
}

bool PixyHidManager::setNativeFlipVertical(bool enabled)
{
    return sendAndCommit(
        paddedShort({kReportId, kGroupFeatures, 0x00, 0x08, 0x00, 0x02, 0x00, 0x02, 0x02, enabled ? 0x01 : 0x00}),
        paddedShort({kReportId, kGroupFeatures, 0x00, 0x07, 0x00, 0x01, 0x00, 0x01, 0x02}));
}

bool PixyHidManager::saveNativePreset(int slot)
{
    if (slot < 1 || slot > 3)
        return false;
    const uint8_t ss = static_cast<uint8_t>(slot);
    if (!sendAndCommit(
            paddedShort({kReportId, kGroupPresets, 0x01, 0x15, 0x00, 0x02, 0x00, 0x02, ss, 0x01}),
            paddedShort({kReportId, kGroupPresets, 0x01, 0x16, 0x00, 0x01, 0x00, 0x01, ss})))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupPresets)
        return false;
    return true;
}

bool PixyHidManager::loadNativePreset(int slot)
{
    if (slot < 1 || slot > 3)
        return false;
    const uint8_t ss = static_cast<uint8_t>(slot);
    if (!sendAndCommit(
            paddedShort({kReportId, kGroupPresets, 0x01, 0x18, 0x00, 0x01, 0x00, 0x01, ss}),
            paddedShort({kReportId, kGroupPresets, 0x01, 0x16, 0x00, 0x01, 0x00, 0x01, ss})))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupPresets)
        return false;
    return true;
}

bool PixyHidManager::nativePtzJog(int axis, float delta)
{
    // Group 03 degree-based relative movement: 09 03 01 19 00 05 00 05 AX DD DD DD DD.
    if (axis < 1 || axis > 2)
        return false;
    QList<uint8_t> payload;
    payload.append(static_cast<uint8_t>(axis));
    appendFloat32(payload, delta);
    return sendCommand(frame(kGroupPresets, 0x01, 0x19, payload));
}

bool PixyHidManager::nativePtzVector(float x, float y, float z)
{
    // Group 63 vector movement: 09 63 01 20 00 0c 00 0c XX XX XX XX YY YY YY YY ZZ ZZ ZZ ZZ.
    QList<uint8_t> payload;
    appendFloat32(payload, x);
    appendFloat32(payload, y);
    appendFloat32(payload, z);
    return sendCommand(frame(kGroupJog, 0x01, 0x20, payload));
}

bool PixyHidManager::setNativeFocusMetering(int mode, int x, int y)
{
    // Group 04 focus/metering: 09 04 00 01 00 05 00 05 MM XX YY 7f 7f.
    if (mode < 0 || mode > 2)
        return false;
    if (x < 0 || x > 127 || y < 0 || y > 127)
        return false;
    QList<uint8_t> payload;
    payload.append(static_cast<uint8_t>(mode));
    payload.append(static_cast<uint8_t>(x));
    payload.append(static_cast<uint8_t>(y));
    payload.append(0x7f);
    payload.append(0x7f);
    if (!sendAndCommit(
            frame(kGroupFeatures, 0x00, 0x01, payload),
            frame(kGroupFeatures, 0x00, 0x03, payload)))
        return false;
    const QByteArray response = readResponse();
    if (decodeResponse(response).value("group") != kGroupFeatures)
        return false;
    return true;
}

QVariantMap PixyHidManager::queryState() const
{
    QVariantMap map;
    map["available"] = available();
    map["devicePath"] = m_devicePath;
    map["tracking"] = m_nativeTracking;
    map["privacy"] = m_nativePrivacy;
    map["gesture"] = m_nativeGesture;
    map["audioMode"] = m_nativeAudioMode;
    map["flipHorizontal"] = m_nativeFlipHorizontal;
    map["flipVertical"] = m_nativeFlipVertical;
    return map;
}
