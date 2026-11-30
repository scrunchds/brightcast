#include "backend.h"

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QSettings>

#include <csignal>

Backend::Backend(QObject *parent)
    : QObject(parent)
{
    m_cameraDevice = new ProCamDevice(this);
    m_cameraDevice->refresh();
    m_captureSession.setVideoSink(&m_videoSink);
    m_captureSession.setRecorder(&m_recorder);
    connect(&m_videoSink, &QVideoSink::videoFrameChanged, this, &Backend::onFrameChanged);
    connect(&m_devices, &QMediaDevices::videoInputsChanged, this, &Backend::refreshDevices);
    connect(&m_devices, &QMediaDevices::audioInputsChanged, this, &Backend::refreshDevices);
    connect(&m_tracker, &AITracker::trackingResultChanged, this, [this](const QVariantMap &result) {
        m_trackingResult = result;
        emit trackingResultChanged();
    });
    connect(&m_streamProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        setError(tr("ffmpeg streaming process failed: %1").arg(m_streamProcess.errorString()));
        m_streaming = false;
        emit streamingStateChanged();
    });
    connect(&m_streamProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code, QProcess::ExitStatus) {
        if (m_streaming && code != 0)
            setError(tr("ffmpeg exited with code %1").arg(code));
        m_streaming = false;
        emit streamingStateChanged();
    });
    const QVariant savedPresets = QSettings().value("ptz/presets");
    if (savedPresets.canConvert<QVariantList>())
        m_ptzPresets = savedPresets.toList();
    m_gestureCooldown.start();
    refreshDevices();
    m_virtualCameraDevice = virtualCameraDevicePath();
    emit virtualCameraChanged();
    m_currentScene = m_scenes.sceneIdAt(0);
    setStatus(tr("Ready"));
}

Backend::~Backend()
{
    stopScreenRecording();
    setVirtualCamera(false);
    stopStream();
    stopRecording();
    stopPreview();
}

QStringList Backend::videoDevices() const { return m_videoDevices; }
QStringList Backend::audioDevices() const { return m_audioDevices; }
QString Backend::currentVideoDevice() const { return m_currentVideoDevice; }
QString Backend::currentAudioDevice() const { return m_currentAudioDevice; }
QString Backend::previewFrame() const { return QStringLiteral("image://preview/current?rev=%1").arg(m_frameRevision); }
bool Backend::recording() const { return m_recording; }
bool Backend::streaming() const { return m_streaming; }
SceneModel *Backend::scenes() { return &m_scenes; }
QString Backend::currentScene() const { return m_currentScene; }
int Backend::aiTrackingMode() const { return m_aiMode; }
QVariantMap Backend::trackingResult() const { return m_trackingResult; }
bool Backend::gestureTrackingActive() const { return m_gestureTrackingActive; }
bool Backend::privateMode() const { return m_privateMode; }
QVariantMap Backend::ptzState() const { return m_ptzState; }
double Backend::digitalZoom() const { return m_digitalZoom; }
QString Backend::zoomWarning() const { return m_zoomWarning; }
QVariantList Backend::ptzPresets() const { return m_ptzPresets; }
QString Backend::status() const { return m_status; }
QImage Backend::currentImage() const { return m_currentImage; }

void Backend::setCurrentVideoDevice(const QString &device)
{
    if (m_currentVideoDevice == device)
        return;
    m_currentVideoDevice = device;
    emit currentDevicesChanged();
    refreshPTZ();
    refreshCameraControls();
}

void Backend::setCurrentAudioDevice(const QString &device)
{
    if (m_currentAudioDevice == device)
        return;
    m_currentAudioDevice = device;
    emit currentDevicesChanged();
}
void Backend::setPrivateMode(bool enabled)
{
    if (m_privateMode == enabled)
        return;
    m_privateMode = enabled;
    if (m_cameraDevice->nativeAvailable())
        m_cameraDevice->setNativePrivacy(enabled);
    if (m_privateMode) {
        stopRecording();
        stopStream();
        stopPreview();
        m_currentImage = QImage();
        ++m_frameRevision;
        m_trackingResult.clear();
        emit frameReadyUrlChanged();
        emit trackingResultChanged();
        setStatus(tr("Private mode: camera and microphone off"));
    } else {
        setStatus(tr("Private mode off"));
    }
    emit privateModeChanged();
}


static bool nodeHasAnyControl(const QString &node, const QStringList &controls)
{
    if (node.isEmpty() || QStandardPaths::findExecutable("v4l2-ctl").isEmpty())
        return false;
    QProcess process;
    process.start("v4l2-ctl", {"-d", node, "--list-ctrls"});
    if (!process.waitForFinished(800) || process.exitStatus() != QProcess::NormalExit)
        return false;
    const QString output = QString::fromUtf8(process.readAllStandardOutput());
    for (const QString &control : controls)
        if (output.contains(control))
            return true;
    return false;
}

void Backend::refreshDevices()
{
    m_cameraDevice->refresh();
    m_videoDevices.clear();
    for (const QCameraDevice &device : QMediaDevices::videoInputs()) {
        QString label = device.description();
        const QString node = QString::fromUtf8(device.id());
        // Multi-camera units expose several nodes under one card name; only
        // the node with pan/tilt/zoom controls is the PTZ camera. Zoom-only
        // devices (e.g. standard webcams) still expose camera controls but
        // lack the physical pan/tilt axes of a motorized PTZ camera.
        if (node.startsWith("/dev/video") && nodeHasAnyControl(node, {"pan_absolute", "tilt_absolute", "zoom_absolute"}))
            label += tr(" (PTZ camera)");
        m_videoDevices << label;
    }
    m_audioDevices.clear();
    for (const QAudioDevice &device : QMediaDevices::audioInputs())
        m_audioDevices << device.description();
    if (m_currentVideoDevice.isEmpty() && !m_videoDevices.isEmpty())
        m_currentVideoDevice = m_videoDevices.first();
    if (m_currentAudioDevice.isEmpty() && !m_audioDevices.isEmpty())
        m_currentAudioDevice = m_audioDevices.first();
    emit devicesChanged();
    refreshPTZ();
    refreshCameraControls();
    emit cameraFormatsChanged();
    emit currentDevicesChanged();
}

static QString formatDescription(const QCameraFormat &format)
{
    return QStringLiteral("%1x%2 @ %3fps").arg(format.resolution().width()).arg(format.resolution().height()).arg(format.maxFrameRate());
}

// "Default" (empty setting) keeps the camera's own default format.
static QCameraFormat formatForDescription(const QCameraDevice &device, const QString &description)
{
    if (description.isEmpty())
        return QCameraFormat();
    for (const QCameraFormat &format : device.videoFormats()) {
        if (formatDescription(format) == description)
            return format;
    }
    return QCameraFormat();
}

bool Backend::startPreview()
{
    if (m_privateMode) {
        setError(tr("Private mode is on. Camera and microphone stay off."));
        return false;
    }
    stopPreview();
    const QCameraDevice cameraDevice = cameraDeviceForName(m_currentVideoDevice);
    if (cameraDevice.isNull()) {
        setError(tr("No video input is available."));
        return false;
    }
    m_camera.reset(new QCamera(cameraDevice));
    const QCameraFormat selected = formatForDescription(cameraDevice, m_currentFormat);
    if (!selected.isNull())
        m_camera->setCameraFormat(selected);
    m_captureSession.setCamera(m_camera.data());
    const QAudioDevice audioDevice = audioDeviceForName(m_currentAudioDevice);
    if (!audioDevice.isNull()) {
        m_audioInput.reset(new QAudioInput(audioDevice));
        m_audioInput->setVolume(float(m_audioVolume));
        m_audioInput->setMuted(m_audioMuted);
        m_captureSession.setAudioInput(m_audioInput.data());
    }
    m_camera->start();
    setStatus(tr("Preview started"));
    return true;
}

void Backend::stopPreview()
{
    if (m_camera)
        m_camera->stop();
    m_captureSession.setCamera(nullptr);
    m_captureSession.setAudioInput(nullptr);
    m_audioInput.reset();
    m_camera.reset();
    setStatus(tr("Preview stopped"));
}

bool Backend::startRecording(const QString &path)
{
    if (m_privateMode) {
        setError(tr("Private mode is on. Recording is disabled."));
        return false;
    }
    const QString target = path.isEmpty() ? (QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/procamstudio-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss") + ".mp4") : path;
    if (!m_camera && !startPreview())
        return false;
    QDir().mkpath(QFileInfo(target).absolutePath());
    m_recorder.setOutputLocation(QUrl::fromLocalFile(target));
    m_recorder.record();
    m_recording = true;
    emit recordingStateChanged();
    setStatus(tr("Recording to %1").arg(target));
    return true;
}

void Backend::stopRecording()
{
    if (m_recording)
        m_recorder.stop();
    if (m_recording) {
        m_recording = false;
        emit recordingStateChanged();
        setStatus(tr("Recording stopped"));
    }
}

bool Backend::startStream(const QString &url, const QString &key)
{
    if (m_privateMode) {
        setError(tr("Private mode is on. Streaming is disabled."));
        return false;
    }
    if (url.trimmed().isEmpty()) {
        setError(tr("Stream URL is required."));
        return false;
    }
    if (m_streaming)
        stopStream();
    const QCameraDevice device = cameraDeviceForName(m_currentVideoDevice);
    const QString deviceId = QString::fromUtf8(device.id());
    QString target = url;
    if (!key.trimmed().isEmpty() && !target.endsWith('/'))
        target += '/';
    target += key.trimmed();

    QStringList args;
    if (deviceId.startsWith("/dev/video"))
        args << "-f" << "v4l2" << "-i" << deviceId;
    else
        args << "-f" << "lavfi" << "-i" << "testsrc=size=1280x720:rate=30";
    // Mic audio with the selected processing mode; Live / Noise-Cancel /
    // Original behaviour implemented as an ffmpeg filter chain.
    args << "-f" << "pulse" << "-i" << "default"
         << "-filter:a" << micFilterArgs()
         << "-c:a" << "aac" << "-b:a" << "128k";
    args << "-f" << "flv" << "-vcodec" << "libx264" << "-preset" << "veryfast" << target;
    m_streamProcess.start("ffmpeg", args);
    if (!m_streamProcess.waitForStarted(1500)) {
        setError(tr("Could not start ffmpeg: %1").arg(m_streamProcess.errorString()));
        return false;
    }
    m_streaming = true;
    emit streamingStateChanged();
    setStatus(tr("Streaming"));
    return true;
}

void Backend::stopStream()
{
    if (m_streamProcess.state() != QProcess::NotRunning) {
        m_streamProcess.terminate();
        if (!m_streamProcess.waitForFinished(1500))
            m_streamProcess.kill();
    }
    if (m_streaming) {
        m_streaming = false;
        emit streamingStateChanged();
        setStatus(tr("Streaming stopped"));
    }
}

bool Backend::switchScene(const QString &id)
{
    if (m_currentScene == id)
        return true;
    if (m_scenes.scene(id).isEmpty())
        return false;
    m_currentScene = id;
    const QVariantMap scene = m_scenes.scene(id);
    setAITracking(scene.value("aiTrackingMode", 0).toInt());
    emit sceneChanged();
    return true;
}

QString Backend::addScene(const QString &name)
{
    const QString id = m_scenes.addScene(name);
    switchScene(id);
    return id;
}

bool Backend::removeScene(const QString &id)
{
    const bool ok = m_scenes.removeScene(id);
    if (ok && m_currentScene == id)
        switchScene(m_scenes.sceneIdAt(0));
    return ok;
}

bool Backend::setFilter(const QString &id, const QVariantMap &params)
{
    if (!m_filters.availableFilters().contains(id))
        return false;
    m_filterParams.insert(id, params);
    setStatus(tr("Filter updated: %1").arg(id));
    return true;
}

bool Backend::setLUT(const QString &path)
{
    if (!path.isEmpty() && !QFileInfo::exists(path)) {
        setError(tr("LUT file does not exist: %1").arg(path));
        return false;
    }
    m_filterParams.insert("lut", QVariantMap{{"path", path}});
    setStatus(path.isEmpty() ? tr("LUT cleared") : tr("LUT loaded"));
    return true;
}

void Backend::setAITracking(int mode)
{
    if (m_aiMode == mode)
        return;
    m_aiMode = mode;
    // Native PIXY tracking drives the camera's own motor; software tracking
    // stays as the fallback when the HID node is unavailable.
    const bool nativeTracking = m_cameraDevice->nativeAvailable();
    if (nativeTracking)
        m_cameraDevice->setNativeTracking(mode != 0);
    // When native tracking drives the camera, keep the software tracker off
    // so it doesn't fight the motor.
    m_tracker.setMode(nativeTracking && mode != 0 ? 0 : mode);
    // Manual (Off) must drop the last bbox immediately, and any mode switch
    // must not keep showing a result detected under the previous mode.
    m_trackingResult.clear();
    m_gestureHoldActive = false;
    m_gestureToggleArmed = true;
    emit trackingResultChanged();
    emit aiTrackingChanged();
}

QString Backend::captureScreenshot(const QString &path)
{
    const QString target = path.isEmpty() ? defaultScreenshotPath() : path;
    if (m_currentImage.isNull()) {
        setError(tr("No preview frame is available for screenshot."));
        return {};
    }
    QDir().mkpath(QFileInfo(target).absolutePath());
    if (!m_currentImage.save(target)) {
        setError(tr("Could not write screenshot: %1").arg(target));
        return {};
    }
    setStatus(tr("Screenshot saved to %1").arg(target));
    return target;
}

void Backend::refreshPTZ()
{
    const QVariantMap next = queryPtzState();
    if (m_ptzState == next)
        return;
    m_ptzState = next;
    emit ptzStateChanged();
}

bool Backend::setPTZ(int pan, int tilt, int zoom)
{
    if (m_privateMode) {
        setError(tr("Private mode is on. PTZ control is disabled."));
        return false;
    }
    refreshPTZ();
    if (!m_ptzState.value("available").toBool()) {
        setError(tr("This camera does not expose PTZ controls."));
        return false;
    }
    bool ok = true;
    // Only write axes whose value actually changes: redundant writes to
    // pan_absolute/tilt_absolute can make the camera drift or visibly move
    // when the user only asked for zoom.
    const auto writeAxis = [this](const QString &key, const QString &control, int value) {
        const QVariantMap axis = m_ptzState.value(key).toMap();
        if (axis.isEmpty() || axis.value("value", value).toInt() == snapControl(key, value))
            return true;
        return setV4l2Control(control, snapControl(key, value));
    };
    if (m_ptzState.contains("pan")) ok = writeAxis("pan", "pan_absolute", pan) && ok;
    if (m_ptzState.contains("tilt")) ok = writeAxis("tilt", "tilt_absolute", tilt) && ok;
    if (m_ptzState.contains("zoom")) ok = writeAxis("zoom", "zoom_absolute", zoom) && ok;
    refreshPTZ();
    if (ok)
        setStatus(tr("PTZ updated"));
    return ok;
}

// These PTZ cameras hide hardware zoom at 4K and 1080p60: the driver accepts
// the write but the sensor does not crop. The camera may not be streaming yet,
// so fall back to the selected format string.
bool Backend::hardwareZoomAvailable() const
{
    QSize size;
    if (m_camera) {
        const QCameraFormat format = m_camera->cameraFormat();
        if (!format.isNull())
            size = format.resolution();
    }
    if (size.isEmpty() && !m_currentFormat.isEmpty()) {
        const int x = m_currentFormat.indexOf('x');
        if (x > 0) {
            const int width = m_currentFormat.left(x).toInt();
            const int height = m_currentFormat.mid(x + 1).section(' ', 0, 0).toInt();
            if (width > 0 && height > 0)
                size = QSize(width, height);
        }
    }
    if (size.isEmpty())
        return true;
    if (size == QSize(3840, 2160))
        return false;
    if (size == QSize(1920, 1080) && m_currentFormat.contains("60fps"))
        return false;
    return true;
}

bool Backend::setPTZZoom(int zoom)
{
    if (m_privateMode) {
        setError(tr("Private mode is on. PTZ control is disabled."));
        return false;
    }
    refreshPTZ();
    if (!m_ptzState.value("available").toBool()) {
        setError(tr("This camera does not expose PTZ controls."));
        return false;
    }
    if (!m_ptzState.contains("zoom"))
        return false;
    const bool ok = setV4l2Control("zoom_absolute", snapControl("zoom", zoom));
    refreshPTZ();
    // The phantom-write quirk (driver accepts the write but the sensor does
    // not crop) is specific to motorized PTZ cameras. Zoom-only cameras have
    // real sensor zoom; trust the hardware write there.
    const bool motorized = m_ptzState.contains("pan") || m_ptzState.contains("tilt");
    if (!hardwareZoomAvailable() && motorized) {
        // The driver accepts the write at 4K/1080p60 but the sensor does not
        // crop; mirror the request into the digital zoom path so the user
        // sees a change on screen.
        setDigitalZoom(zoom / 100.0);
        setZoomWarning(tr("Hardware zoom is unavailable at this resolution; digital zoom applied instead."));
        setStatus(tr("Digital zoom applied (hardware zoom unavailable)"));
        return ok;
    }
    if (ok)
        setStatus(tr("PTZ updated"));
    return ok;
}

int Backend::snapControl(const QString &key, int value) const
{
    return snapControlValue(m_ptzState.value(key).toMap(), value);
}

int Backend::snapControlValue(const QVariantMap &control, int value) const
{
    // Drivers silently round values off their step grid back to the previous
    // allowed value (observed on real hardware: pan_absolute=1000 became 0), so
    // snap every write to min + k*step before sending it.
    if (control.isEmpty())
        return value;
    const int min = control.value("min", 0).toInt();
    const int max = control.value("max", 0).toInt();
    const int step = qMax(1, control.value("step", 1).toInt());
    const int snapped = min + qRound(double(qBound(min, value, max) - min) / step) * step;
    return qBound(min, snapped, max);
}

bool Backend::adjustPTZ(int panDelta, int tiltDelta, int zoomDelta)
{
    refreshPTZ();
    // Quantize deltas to whole steps so each press moves at least one step,
    // never to a value the driver would round away.
    const auto stepDelta = [this](const QString &key, int delta) {
        const int step = qMax(1, m_ptzState.value(key).toMap().value("step", 1).toInt());
        if (delta == 0)
            return 0;
        const int magnitude = qMax(step, qAbs(delta) / step * step);
        return delta < 0 ? -magnitude : magnitude;
    };
    const auto clampControl = [this](const QString &key, int delta) {
        const QVariantMap control = m_ptzState.value(key).toMap();
        return qBound(control.value("min", 0).toInt(), control.value("value", 0).toInt() + delta, control.value("max", 0).toInt());
    };
    return setPTZ(clampControl("pan", stepDelta("pan", panDelta)), clampControl("tilt", stepDelta("tilt", tiltDelta)), clampControl("zoom", stepDelta("zoom", zoomDelta)));
}

bool Backend::resetPTZ()
{
    refreshPTZ();
    const auto defaultValue = [this](const QString &key) {
        const QVariantMap control = m_ptzState.value(key).toMap();
        return control.value("default", 0).toInt();
    };
    return setPTZ(defaultValue("pan"), defaultValue("tilt"), defaultValue("zoom"));
}

void Backend::setDigitalZoom(double zoom)
{
    zoom = qBound(1.0, zoom, 1.5);
    if (qFuzzyCompare(m_digitalZoom, zoom))
        return;
    m_digitalZoom = zoom;
    if (zoom > 1.0)
        setZoomWarning(tr("Digital zoom is cropping the preview up to 1.5x."));
    emit digitalZoomChanged();
}

bool Backend::savePtzPreset(const QString &name)
{
    refreshPTZ();
    if (!m_ptzState.value("available").toBool())
        return false;
    const QString presetName = name.trimmed().isEmpty() ? tr("Preset %1").arg(m_ptzPresets.size() + 1) : name.trimmed();
    const QVariantMap preset{{"name", presetName}, {"pan", m_ptzState.value("pan").toMap().value("value", 0)}, {"tilt", m_ptzState.value("tilt").toMap().value("value", 0)}, {"zoom", m_ptzState.value("zoom").toMap().value("value", 0)}, {"digitalZoom", m_digitalZoom}};
    m_ptzPresets.append(preset);
    savePtzPresets();
    emit ptzPresetsChanged();
    setStatus(tr("PTZ preset saved"));
    return true;
}

bool Backend::recallPtzPreset(int index)
{
    if (index < 0 || index >= m_ptzPresets.size())
        return false;
    const QVariantMap preset = m_ptzPresets.at(index).toMap();
    setDigitalZoom(preset.value("digitalZoom", 1.0).toDouble());
    return setPTZ(preset.value("pan", 0).toInt(), preset.value("tilt", 0).toInt(), preset.value("zoom", 0).toInt());
}

bool Backend::removePtzPreset(int index)
{
    if (index < 0 || index >= m_ptzPresets.size())
        return false;
    m_ptzPresets.removeAt(index);
    savePtzPresets();
    emit ptzPresetsChanged();
    return true;
}


QVariantMap Backend::check() const
{
    QVariantList video;
    for (const QString &name : m_videoDevices) video << name;
    QVariantList audio;
    for (const QString &name : m_audioDevices) audio << name;
    return {
        {"videoDevices", video},
        {"audioDevices", audio},
        {"ffmpeg", !QStandardPaths::findExecutable("ffmpeg").isEmpty()},
        {"modelsAvailable", m_tracker.modelsAvailable()},
        {"modelDirectory", m_tracker.modelDirectory()},
        {"gestureToggle", true},
        {"privateMode", m_privateMode},
        {"ptz", m_ptzState},
        {"digitalZoom", m_digitalZoom},
        {"zoomWarning", m_zoomWarning},
        {"ptzPresets", m_ptzPresets},
        {"cameraControls", m_cameraControls},
        {"screenRecorder", !QStandardPaths::findExecutable("wf-recorder").isEmpty()},
        {"virtualCamera", QVariantMap{{"available", virtualCameraAvailable()}, {"active", m_virtualCameraActive}, {"device", m_virtualCameraDevice}}},
        {"cameraFormats", cameraFormats()},
        {"currentFormat", m_currentFormat},
        {"micMode", m_micMode},
        {"focusArea", m_focusArea},
        {"virtualCameraSize", m_virtualCameraSizeSetting},
        {"audioVolume", m_audioVolume},
        {"audioMuted", m_audioMuted},
        {"v4l2Nodes", []() {
            QVariantList nodes;
            QDir dev("/dev");
            const QStringList entries = dev.entryList(QStringList() << "video*", QDir::System, QDir::Name);
            for (const QString &entry : entries) {
                QFile nameFile(QStringLiteral("/sys/class/video4linux/%1/name").arg(entry));
                if (!nameFile.open(QIODevice::ReadOnly))
                    continue;
                nodes << QVariantMap{{"node", "/dev/" + entry}, {"name", QString::fromUtf8(nameFile.readAll()).trimmed()}};
            }
            return nodes;
        }()}
    };
}

void Backend::onFrameChanged(const QVideoFrame &frame)
{
    if (!frame.isValid())
        return;
    QImage image = frame.toImage();
    if (image.isNull())
        return;
    if (image.width() >= 3840 || image.height() >= 2160)
        setZoomWarning(tr("Hardware zoom is unavailable at 4K; use Digital Zoom instead."));
    else if (image.width() == 1920 && image.height() == 1080)
        setZoomWarning(tr("Hardware zoom may be unavailable at 1080p60; use Digital Zoom if the camera ignores zoom."));
    image = applyDigitalZoom(image);
    image = applyFocusArea(image);
    image = m_filters.applyAll(image, m_filterParams);
    m_currentImage = image;
    ++m_frameRevision;
    updateVirtualCamera(image);
    if (m_tracker.mode() != AITracker::Off) {
        const QVariantMap result = m_tracker.processImage(image);
        const bool toggleGesture = m_tracker.mode() == AITracker::GestureControl && result.value("gesture").toString() == "open-palm-toggle";
        if (toggleGesture && m_gestureToggleArmed) {
            if (!m_gestureHoldActive) {
                m_gestureHoldActive = true;
                m_gestureHoldTimer.restart();
            } else if (m_gestureHoldTimer.elapsed() >= 2000) {
                m_gestureTrackingActive = !m_gestureTrackingActive;
                m_gestureToggleArmed = false;
                m_gestureHoldActive = false;
                emit gestureTrackingActiveChanged();
                setStatus(m_gestureTrackingActive ? tr("Gesture enabled tracking") : tr("Gesture paused tracking"));
            }
        } else if (!toggleGesture) {
            m_gestureHoldActive = false;
            m_gestureToggleArmed = true;
        }
        if (m_tracker.mode() == AITracker::GestureControl && !m_gestureTrackingActive) {
            m_trackingResult.insert("valid", false);
            emit trackingResultChanged();
        }
    }
    emit frameReady(m_currentImage);
    emit frameReadyUrlChanged();
}

QCameraDevice Backend::cameraDeviceForName(const QString &name) const
{
    const auto devices = QMediaDevices::videoInputs();
    for (const QCameraDevice &device : devices) {
        if (device.description() == name)
            return device;
    }
    // Device labels may carry capability suffixes such as " (PTZ camera)".
    const int suffix = name.lastIndexOf(" (");
    if (suffix > 0) {
        const QString base = name.left(suffix);
        for (const QCameraDevice &device : devices) {
            if (device.description() == base)
                return device;
        }
    }
    return devices.isEmpty() ? QCameraDevice{} : devices.first();
}


QVariantList Backend::cameraFormats() const
{
    QVariantList formats;
    formats << QString();
    const QCameraDevice device = cameraDeviceForName(m_currentVideoDevice);
    for (const QCameraFormat &format : device.videoFormats())
        formats << formatDescription(format);
    return formats;
}

QString Backend::currentFormat() const { return m_currentFormat; }

void Backend::setCurrentFormat(const QString &format)
{
    if (format == m_currentFormat)
        return;
    m_currentFormat = format;
    emit cameraFormatsChanged();
    if (m_camera) {
        stopPreview();
        startPreview();
    }
}


QAudioDevice Backend::audioDeviceForName(const QString &name) const
{
    const auto devices = QMediaDevices::audioInputs();
    for (const QAudioDevice &device : devices) {
        if (device.description() == name)
            return device;
    }
    return devices.isEmpty() ? QAudioDevice{} : devices.first();
}

QString Backend::currentVideoDevicePath() const
{
    const QCameraDevice device = cameraDeviceForName(m_currentVideoDevice);
    const QString id = QString::fromUtf8(device.id());
    return id.startsWith("/dev/video") ? id : QString();
}

QVariantMap Backend::queryPtzState() const
{
    QVariantMap state{{"available", false}, {"device", currentVideoDevicePath()}};
    if (state.value("device").toString().isEmpty() || QStandardPaths::findExecutable("v4l2-ctl").isEmpty())
        return state;

    QProcess process;
    process.start("v4l2-ctl", {"-d", state.value("device").toString(), "--list-ctrls"});
    if (!process.waitForFinished(800) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return state;

    const QString output = QString::fromUtf8(process.readAllStandardOutput());
    const QRegularExpression lineRe(R"((pan_absolute|tilt_absolute|zoom_absolute)\s+[^:]*:\s*min=([-0-9]+)\s+max=([-0-9]+)\s+step=([-0-9]+)\s+default=([-0-9]+)\s+value=([-0-9]+))");
    auto it = lineRe.globalMatch(output);
    while (it.hasNext()) {
        const auto match = it.next();
        const QString key = match.captured(1) == "pan_absolute" ? "pan" : match.captured(1) == "tilt_absolute" ? "tilt" : "zoom";
        state.insert(key, QVariantMap{{"min", match.captured(2).toInt()}, {"max", match.captured(3).toInt()}, {"step", qMax(1, match.captured(4).toInt())}, {"default", match.captured(5).toInt()}, {"value", match.captured(6).toInt()}});
        state.insert("available", true);
    }
    return state;
}

bool Backend::setV4l2Control(const QString &control, int value)
{
    const QString device = currentVideoDevicePath();
    if (device.isEmpty() || QStandardPaths::findExecutable("v4l2-ctl").isEmpty())
        return false;
    QProcess process;
    process.start("v4l2-ctl", {"-d", device, "-c", QStringLiteral("%1=%2").arg(control).arg(value)});
    if (!process.waitForFinished(1000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        setError(tr("PTZ control failed: %1").arg(QString::fromUtf8(process.readAllStandardError()).trimmed()));
        return false;
    }
    return true;
}

QImage Backend::applyDigitalZoom(const QImage &image) const
{
    if (image.isNull() || m_digitalZoom <= 1.0)
        return image;
    const int croppedWidth = qMax(1, int(image.width() / m_digitalZoom));
    const int croppedHeight = qMax(1, int(image.height() / m_digitalZoom));
    const QRect crop((image.width() - croppedWidth) / 2, (image.height() - croppedHeight) / 2, croppedWidth, croppedHeight);
    return image.copy(crop).scaled(image.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

void Backend::setZoomWarning(const QString &warning)
{
    if (m_zoomWarning == warning)
        return;
    m_zoomWarning = warning;
    emit zoomWarningChanged();
}

void Backend::savePtzPresets() const
{
    QSettings().setValue("ptz/presets", m_ptzPresets);
}

QVariantList Backend::cameraControls() const { return m_cameraControls; }
bool Backend::screenRecording() const { return m_screenRecording; }

void Backend::refreshCameraControls()
{
    const QVariantList next = queryCameraControls();
    if (m_cameraControls == next)
        return;
    m_cameraControls = next;
    emit cameraControlsChanged();
}

QVariantList Backend::queryCameraControls() const
{
    // Same inventory the PTZ query uses, but keep every V4L2 control so the
    // UI can show whatever this camera exposes (brightness, white balance,
    // exposure, focus, ...) instead of a hard-coded subset.
    QVariantList controls;
    const QString device = currentVideoDevicePath();
    if (device.isEmpty() || QStandardPaths::findExecutable("v4l2-ctl").isEmpty())
        return controls;

    QProcess process;
    process.start("v4l2-ctl", {"-d", device, "--list-ctrls"});
    if (!process.waitForFinished(800) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return controls;

    const QString output = QString::fromUtf8(process.readAllStandardOutput());
    const QRegularExpression lineRe(R"(^\s*([a-z_0-9]+)\s+0x[0-9a-f]+\s+\((int|bool|menu)\)\s*:\s*min=(-?\d+)\s+max=(-?\d+)\s+step=(-?\d+)\s+default=(-?\d+)\s+value=(-?\d+)(?:\s+flags=([a-z,\- ]*))?$)", QRegularExpression::MultilineOption);
    auto it = lineRe.globalMatch(output);
    while (it.hasNext()) {
        const auto match = it.next();
        QVariantMap control{
            {"id", match.captured(1)},
            {"type", match.captured(2)},
            {"min", match.captured(3).toInt()},
            {"max", match.captured(4).toInt()},
            {"step", qMax(1, match.captured(5).toInt())},
            {"default", match.captured(6).toInt()},
            {"value", match.captured(7).toInt()},
            {"active", !match.captured(8).contains("inactive")}
        };
        controls.append(control);
    }
    return controls;
}

bool Backend::setCameraControl(const QString &id, int value)
{
    if (m_privateMode) {
        setError(tr("Private mode is on. Camera controls are disabled."));
        return false;
    }
    refreshCameraControls();
    for (const QVariant &entry : m_cameraControls) {
        const QVariantMap control = entry.toMap();
        if (control.value("id").toString() != id)
            continue;
        if (!control.value("active", true).toBool()) {
            setError(tr("%1 is inactive; switch the related automatic control off first.").arg(id));
            return false;
        }
        if (!setV4l2Control(id, snapControlValue(control, value)))
            return false;
        refreshCameraControls();
        setStatus(tr("Camera control updated: %1").arg(id));
        return true;
    }
    setError(tr("This camera does not expose the %1 control.").arg(id));
    return false;
}

bool Backend::resetCameraControls()
{
    refreshCameraControls();
    bool ok = true;
    for (const QVariant &entry : m_cameraControls) {
        const QVariantMap control = entry.toMap();
        if (!control.value("active", true).toBool())
            continue;
        if (!setV4l2Control(control.value("id").toString(), control.value("default", 0).toInt()))
            ok = false;
    }
    refreshCameraControls();
    if (ok)
        setStatus(tr("Camera controls reset to defaults"));
    return ok;
}

bool Backend::startScreenRecording(const QString &path)
{
    if (m_screenRecording)
        stopScreenRecording();
    if (QStandardPaths::findExecutable("wf-recorder").isEmpty()) {
        setError(tr("wf-recorder is required for screen recording. Install it with: omarchy-pkg-add wf-recorder"));
        return false;
    }
    const QString target = path.isEmpty()
        ? (QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/procamstudio-screen-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss") + ".mp4")
        : path;
    QDir().mkpath(QFileInfo(target).absolutePath());
    QFile::remove(target);
    m_screenRecorder.start("wf-recorder", {"-f", target, "-c", "libx264", "-r", "30"});
    if (!m_screenRecorder.waitForStarted(2000)) {
        setError(tr("Could not start wf-recorder: %1").arg(m_screenRecorder.errorString()));
        return false;
    }
    m_screenRecording = true;
    emit screenRecordingChanged();
    setStatus(tr("Screen recording to %1").arg(target));
    return true;
}

void Backend::stopScreenRecording()
{
    if (m_screenRecorder.state() != QProcess::NotRunning) {
        // wf-recorder finalizes the file on SIGINT; SIGTERM would kill it
        // without writing the mp4 index.
        if (m_screenRecorder.processId() > 0)
            ::kill(m_screenRecorder.processId(), SIGINT);
        if (!m_screenRecorder.waitForFinished(3000))
            m_screenRecorder.kill();
    }
    if (m_screenRecording) {
        m_screenRecording = false;
        emit screenRecordingChanged();
        setStatus(tr("Screen recording stopped"));
    }
}

bool Backend::virtualCameraAvailable() const { return !m_virtualCameraDevice.isEmpty() && !QStandardPaths::findExecutable("ffmpeg").isEmpty(); }
bool Backend::virtualCameraActive() const { return m_virtualCameraActive; }

QString Backend::virtualCameraDevicePath() const
{
    QDir loopbackDir("/sys/class/video4linux");
    for (const QString &entry : loopbackDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile nameFile(loopbackDir.filePath(entry + "/name"));
        if (!nameFile.open(QIODevice::ReadOnly))
            continue;
        const QString name = QString::fromUtf8(nameFile.readAll()).simplified();
        // Exclusive-cap loopback devices report the card label; older builds
        // report the module name.
        if (name.contains("v4l2loopback", Qt::CaseInsensitive) || name.contains("ProCamStudio", Qt::CaseInsensitive)) {
            QString devicePath = "/dev/" + entry;
            if (QFile::exists(devicePath))
                return devicePath;
        }
    }
    return QString();
}

void Backend::refreshVirtualCamera()
{
    const QString device = virtualCameraDevicePath();
    if (device == m_virtualCameraDevice)
        return;
    m_virtualCameraDevice = device;
    if (m_virtualCameraActive && device.isEmpty()) {
        m_virtualCameraActive = false;
        setStatus(tr("Virtual camera lost"));
    }
    emit virtualCameraChanged();
}

QSize Backend::virtualCameraTargetSize() const
{
    const QStringList parts = m_virtualCameraSizeSetting.split('x');
    if (parts.size() == 2)
        return QSize(qMax(1, parts.first().toInt()), qMax(1, parts.last().toInt()));
    return QSize();
}

// Video conferencing and streaming apps expect a stable resolution from a
// virtual camera; when the
// source frame size differs, letterbox it onto the target instead of
// restarting the ffmpeg pipe (which looks like a webcam disconnect).
QImage Backend::letterboxForVirtualCamera(const QImage &image, const QSize &target) const
{
    QImage out(target, QImage::Format_ARGB32);
    out.fill(Qt::black);
    const QSize fitted = image.size().scaled(target, Qt::KeepAspectRatio);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRect((target.width() - fitted.width()) / 2, (target.height() - fitted.height()) / 2, fitted.width(), fitted.height()), image);
    painter.end();
    return out;
}

void Backend::updateVirtualCamera(const QImage &image)
{
    if (!m_virtualCameraActive || image.isNull())
        return;
    const QSize target = virtualCameraTargetSize();
    const QImage out = (target.isEmpty() || target == image.size()) ? image : letterboxForVirtualCamera(image, target);
    if (m_virtualCameraSize != out.size()) {
        m_virtualCameraSize = out.size();
        if (m_virtualCameraProcess.state() != QProcess::NotRunning)
            m_virtualCameraProcess.terminate();
        if (!m_virtualCameraProcess.waitForFinished(500))
            m_virtualCameraProcess.kill();
        const QString args = QStringLiteral(
            "-hide_banner -loglevel error -f rawvideo -pix_fmt bgra "
            "-s %1x%2 -r 30 -i pipe:0 -pix_fmt yuv420p -f v4l2 %3")
            .arg(out.width()).arg(out.height()).arg(m_virtualCameraDevice);
        m_virtualCameraProcess.start("ffmpeg", QProcess::splitCommand(args));
        if (!m_virtualCameraProcess.waitForStarted(1500)) {
            setError(tr("Could not feed the virtual camera: %1").arg(m_virtualCameraProcess.errorString()));
            m_virtualCameraActive = false;
            emit virtualCameraChanged();
            return;
        }
    }
    m_virtualCameraProcess.write(reinterpret_cast<const char *>(out.constBits()), int(out.sizeInBytes()));
}

void Backend::setVirtualCamera(bool active)
{
    if (active && !virtualCameraAvailable()) {
        setError(tr("No v4l2loopback device found (modprobe v4l2loopback)"));
        return;
    }
    if (active == m_virtualCameraActive)
        return;
    if (active) {
        if (m_privateMode) {
            setError(tr("Private mode is on. Virtual camera is disabled."));
            return;
        }
        m_virtualCameraSize = QSize(); // force a fresh pipeline on next frame
        m_virtualCameraActive = true;
        setStatus(tr("Virtual camera active on %1").arg(m_virtualCameraDevice));
    } else {
        if (m_virtualCameraProcess.state() != QProcess::NotRunning) {
            m_virtualCameraProcess.terminate();
            if (!m_virtualCameraProcess.waitForFinished(1000))
                m_virtualCameraProcess.kill();
        }
        m_virtualCameraActive = false;
        m_virtualCameraSize = QSize();
        setStatus(tr("Virtual camera stopped"));
    }
    emit virtualCameraChanged();
}

QString Backend::micMode() const { return m_micMode; }

void Backend::setMicMode(const QString &mode)
{
    const QString normalized = mode == "noise-cancel" || mode == "voice-live" ? mode : QString("original");
    if (normalized == m_micMode)
        return;
    m_micMode = normalized;
    emit micModeChanged();
}

// Audio filter chain fed to the streaming ffmpeg process. Recording uses
// QMediaRecorder, which has no DSP hook, so modes apply to streams.
QString Backend::micFilterArgs() const
{
    QString chain;
    if (m_micMode == "noise-cancel")
        chain = QStringLiteral("highpass=f=100,afftdn=nf=-25");
    else if (m_micMode == "voice-live")
        chain = QStringLiteral("highpass=f=100,afftdn=nf=-25,dynaudnorm=f=150:g=15");
    if (m_audioMuted)
        chain = chain.isEmpty() ? QStringLiteral("anull,volume=0") : chain + QStringLiteral(",volume=0");
    else if (m_audioVolume < 1.0)
        chain = chain.isEmpty() ? QStringLiteral("volume=%1").arg(m_audioVolume) : chain + QStringLiteral(",volume=%1").arg(m_audioVolume);
    return chain.isEmpty() ? QStringLiteral("anull") : chain;
}

QString Backend::focusArea() const { return m_focusArea; }

void Backend::setFocusArea(const QString &area)
{
    const QString normalized = area == "center" || area == "custom" ? area : QString("off");
    if (normalized == m_focusArea)
        return;
    m_focusArea = normalized;
    if (normalized == "custom" && m_focusRect.isEmpty())
        m_focusRect = QRectF(0.3, 0.3, 0.4, 0.4);
    emit focusAreaChanged();
}

void Backend::setFocusRect(const QRectF &rect)
{
    m_focusRect = QRectF(qBound(0.0, rect.x(), 0.9), qBound(0.0, rect.y(), 0.9), qBound(0.1, rect.width(), 0.9), qBound(0.1, rect.height(), 0.9));
    if (m_focusArea != "custom") {
        m_focusArea = "custom";
        emit focusAreaChanged();
    }
}

QString Backend::virtualCameraSize() const { return m_virtualCameraSizeSetting; }

void Backend::setVirtualCameraSize(const QString &size)
{
    const QString normalized = size.trimmed();
    if (normalized == m_virtualCameraSizeSetting)
        return;
    m_virtualCameraSizeSetting = normalized;
    m_virtualCameraSize = QSize(); // restart the feed at the new size
    emit virtualCameraChanged();
}

double Backend::audioVolume() const { return m_audioVolume; }

void Backend::setAudioVolume(double volume)
{
    const double clamped = qBound(0.0, volume, 1.0);
    if (qFuzzyCompare(clamped, m_audioVolume))
        return;
    m_audioVolume = clamped;
    if (m_audioInput)
        m_audioInput->setVolume(float(m_audioVolume));
    emit audioVolumeChanged();
}

bool Backend::audioMuted() const { return m_audioMuted; }

void Backend::setAudioMuted(bool muted)
{
    if (muted == m_audioMuted)
        return;
    m_audioMuted = muted;
    if (m_audioInput)
        m_audioInput->setMuted(m_audioMuted);
    emit audioMutedChanged();
}

void Backend::setFocusPoint(qreal x, qreal y)
{
    setFocusRect(QRectF(x - 0.2, y - 0.2, 0.4, 0.4));
}

QImage Backend::applyFocusArea(const QImage &image) const
{
    if (image.isNull() || m_focusArea == "off")
        return image;
    QRect crop;
    if (m_focusArea == "center") {
        const int width = image.width() * 0.75;
        const int height = image.height() * 0.75;
        crop = QRect((image.width() - width) / 2, (image.height() - height) / 2, width, height);
    } else {
        crop = QRect(int(m_focusRect.x() * image.width()), int(m_focusRect.y() * image.height()), int(m_focusRect.width() * image.width()), int(m_focusRect.height() * image.height()));
    }
    crop = crop.intersected(image.rect());
    if (crop.isEmpty() || crop.size() == image.size())
        return image;
    return image.copy(crop).scaled(image.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
}


void Backend::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void Backend::setError(const QString &message)
{
    setStatus(message);
    emit error(message);
}

QString Backend::defaultScreenshotPath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return dir + "/procamstudio-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss") + ".png";
}

PreviewImageProvider::PreviewImageProvider(Backend *backend)
    : QQuickImageProvider(QQuickImageProvider::Image), m_backend(backend)
{
}

QImage PreviewImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    Q_UNUSED(id)
    QImage image = m_backend ? m_backend->currentImage() : QImage();
    if (image.isNull()) {
        image = QImage(1280, 720, QImage::Format_RGB32);
        image.fill(QColor("#181818"));
    }
    if (size)
        *size = image.size();
    if (requestedSize.isValid())
        return image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return image;
}
