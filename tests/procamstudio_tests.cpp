#include "backend.h"
#include "filter.h"
#include "pixyhid.h"
#include "portalfilepicker.h"
#include "scene.h"
#include "theme.h"
#include "translator.h"
#include "ai/tracker.h"

#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class ProCamStudioTests : public QObject
{
    Q_OBJECT
private slots:
    void sceneModelKeepsAtLeastOneScene()
    {
        SceneModel model;
        QCOMPARE(model.rowCount(), 1);
        const QString id = model.addScene("Second");
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.renameScene(id, "Renamed"));
        QCOMPARE(model.scene(id).value("name").toString(), QString("Renamed"));
        QVERIFY(model.removeScene(id));
        QVERIFY(!model.removeScene(model.sceneIdAt(0)));
    }

    void filterDefaultsAndApplication()
    {
        FilterRegistry registry;
        QVERIFY(registry.availableFilters().contains("brightness"));
        QImage image(2, 2, QImage::Format_RGB32);
        image.fill(QColor(100, 100, 100));
        const QImage out = registry.applyAll(image, {{"brightness", QVariantMap{{"amount", 20}}}});
        QVERIFY(QColor(out.pixel(0, 0)).red() > 100);
    }

    void trackerProducesResultForBrightSubject()
    {
        AITracker tracker;
        tracker.setMode(AITracker::FaceAutoFrame);
        QImage image(200, 100, QImage::Format_RGB32);
        image.fill(Qt::black);
        QPainter painter(&image);
        painter.fillRect(QRect(80, 20, 50, 50), QColor(240, 200, 180));
        painter.end();
        const QVariantMap result = tracker.processImage(image);
        QVERIFY(result.value("valid").toBool());
        QVERIFY(result.value("confidence").toDouble() > 0.0);
    }

    void gestureModeEmitsToggleGesture()
    {
        AITracker tracker;
        tracker.setMode(AITracker::GestureControl);
        QImage image(200, 100, QImage::Format_RGB32);
        image.fill(Qt::black);
        QPainter painter(&image);
        painter.fillRect(QRect(70, 15, 70, 70), QColor(245, 215, 190));
        painter.end();
        const QVariantMap result = tracker.processImage(image);
        QVERIFY(result.value("valid").toBool());
        QCOMPARE(result.value("gesture").toString(), QString("open-palm-toggle"));
    }

    void themeParsesFallbackFile()
    {
        QTemporaryDir dir;
        QFile file(dir.path() + "/colors.toml");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("accent = '#123456'\nbackground = '#010203'\nforeground = '#eeeeee'\n");
        file.close();
        Theme theme(file.fileName());
        QCOMPARE(theme.accent(), QColor("#123456"));
        QCOMPARE(theme.bgColor(), QColor("#010203"));
    }

    void backendCheckReturnsExpectedKeys()
    {
        Backend backend;
        const QVariantMap check = backend.check();
        QVERIFY(check.contains("videoDevices"));
        QVERIFY(check.contains("audioDevices"));
        QVERIFY(check.contains("ffmpeg"));
        QVERIFY(check.contains("modelsAvailable"));
        QVERIFY(check.contains("ptz"));
        QVERIFY(check.contains("digitalZoom"));
        QVERIFY(check.contains("zoomWarning"));
        QVERIFY(check.contains("ptzPresets"));
        QVERIFY(check.contains("cameraControls"));
        QVERIFY(check.contains("screenRecorder"));
    }

    void cameraControlsExposedAndWritable()
    {
        Backend backend;
        const QVariantList controls = backend.check().value("cameraControls").toList();
        if (controls.isEmpty())
            QSKIP("No V4L2 camera with controls is connected");
        bool foundBrightness = false;
        for (const QVariant &entry : controls) {
            const QVariantMap control = entry.toMap();
            if (control.value("id").toString() == "brightness") {
                foundBrightness = true;
                QCOMPARE(control.value("type").toString(), QString("int"));
            }
        }
        QVERIFY(foundBrightness);
        QVERIFY(!backend.setCameraControl("does_not_exist", 1));
    }

    void smoothFilterBlursWhenEnabled()
    {
        FilterRegistry registry;
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::black);
        QPainter painter(&image);
        for (int i = 0; i < 64; i += 2)
            painter.fillRect(i, 0, 1, 64, Qt::white);
        painter.end();

        const QImage untouched = registry.applyAll(image, {{"smooth", QVariantMap{{"amount", 0.0}}}});
        QCOMPARE(untouched.pixel(0, 32), image.pixel(0, 32));

        const QImage smoothed = registry.applyAll(image, {{"smooth", QVariantMap{{"amount", 0.9}}}});
        QVERIFY2(smoothed.pixel(0, 32) != untouched.pixel(0, 32), "smoothing did not alter a hard edge");
    }

    void micModeAndFocusAreaSetters()
    {
        Backend backend;
        backend.setMicMode("noise-cancel");
        QCOMPARE(backend.check().value("micMode").toString(), QString("noise-cancel"));
        backend.setMicMode("bogus");
        QCOMPARE(backend.check().value("micMode").toString(), QString("original"));

        const QVariantMap check = backend.check();
        QVERIFY(check.contains("focusArea"));
        QVERIFY(check.contains("virtualCamera"));
        QCOMPARE(check.value("focusArea").toString(), QString("off"));

        backend.setFocusPoint(0.7, 0.4);
        QCOMPARE(backend.check().value("focusArea").toString(), QString("custom"));
        backend.setFocusArea("center");
        QCOMPARE(backend.check().value("focusArea").toString(), QString("center"));
        backend.setFocusArea("bogus");
        QCOMPARE(backend.check().value("focusArea").toString(), QString("off"));
    }

    void virtualCameraTogglesWithoutFrames()
    {
        Backend backend;
        const QVariantMap virtualCam = backend.check().value("virtualCamera").toMap();
        if (!virtualCam.value("available").toBool())
            QSKIP("No v4l2loopback device is loaded");
        QCOMPARE(virtualCam.value("device").toString(), QString("/dev/video20"));
        QVERIFY(!backend.virtualCameraActive());
        QVERIFY(backend.check().value("virtualCamera").toMap().value("available").toBool());
        backend.setVirtualCamera(true);
        QVERIFY(backend.virtualCameraActive());
        backend.setVirtualCamera(false);
        QVERIFY(!backend.virtualCameraActive());
    }

    void whiteboardFilterStretchesAndDesaturates()
    {
        FilterRegistry registry;
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::blue);
        image.setPixel(10, 10, qRgb(30, 30, 30));
        image.setPixel(40, 40, qRgb(200, 200, 200));

        const QImage untouched = registry.applyAll(image, {{"whiteboard", QVariantMap{{"amount", 0.0}}}});
        QCOMPARE(untouched.pixel(10, 10), image.pixel(10, 10));

        const QImage enhanced = registry.applyAll(image, {{"whiteboard", QVariantMap{{"amount", 1.0}}}});
        QVERIFY2(enhanced.pixel(10, 10) != untouched.pixel(10, 10), "whiteboard mode did not alter the frame");
        const QColor low = enhanced.pixel(10, 10);
        const QColor high = enhanced.pixel(40, 40);
        QVERIFY(qGray(high.rgb()) > qGray(low.rgb()));
        QVERIFY(low.red() == low.green() && low.green() == low.blue());
    }

    void privateModeBlocksCapture()
    {
        Backend backend;
        backend.setPrivateMode(true);
        QVERIFY(backend.privateMode());
        QVERIFY(!backend.startPreview());
        QVERIFY(!backend.startRecording(QString()));
        QVERIFY(!backend.startStream("rtmp://localhost/live", "test"));
        QVERIFY(!backend.resetPTZ());
        const QVariantMap check = backend.check();
        QCOMPARE(check.value("privateMode").toBool(), true);
    }

    void digitalZoomClampsToSupportedRange()
    {
        Backend backend;
        backend.setDigitalZoom(2.0);
        QCOMPARE(backend.digitalZoom(), 1.5);
        backend.setDigitalZoom(0.5);
        QCOMPARE(backend.digitalZoom(), 1.0);
        QVERIFY(!backend.removePtzPreset(-1));
    }

    void aiModeComboBoxDrivesBackend()
    {
        Backend backend;
        Theme theme;
        Translator translator;
        PortalFilePicker filePicker;
        QQmlApplicationEngine engine;
        engine.addImageProvider("preview", new PreviewImageProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("filePicker", &filePicker);
        engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(window);

        // The Material style ComboBox reports a generated class name
        // (ComboBox_QMLTYPE_N), so find the control by objectName instead.
        QObject *combo = window->findChild<QObject *>(QStringLiteral("aiMode"));
        QVERIFY2(combo, "aiMode ComboBox not found in Main.qml");
        QMetaObject::invokeMethod(combo, "forceActiveFocus");

        // Down/Up move currentIndex while the popup is closed; Return
        // activates the highlighted item and emits activated(currentIndex).
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.aiTrackingMode(), 1);

        // Switching to another mode drops the stale result.
        QTest::keyClick(window, Qt::Key_Up);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.aiTrackingMode(), 0);
        QVERIFY(backend.trackingResult().isEmpty());
    }

    void pixyhidManagerSafelyHandlesMissingDevice()
    {
        PixyHidManager hid;
        hid.refresh();
        const QVariantMap state = hid.queryState();
        QVERIFY(state.contains("available"));
        QVERIFY(state.contains("devicePath"));
        QVERIFY(state.contains("tracking"));
        QVERIFY(state.contains("privacy"));
        QVERIFY(state.contains("gesture"));
        QVERIFY(state.contains("audioMode"));
        QVERIFY(state.contains("flipHorizontal"));
        QVERIFY(state.contains("flipVertical"));
        // Native setters on a machine without a PIXY HID node must fail
        // cleanly instead of throwing or wedging.
        const bool available = state.value("available").toBool();
        if (!available) {
            QVERIFY(!hid.setNativeTracking(true));
            QVERIFY(!hid.setNativePrivacy(true));
            QVERIFY(!hid.setNativeGesture(true));
            QVERIFY(!hid.setNativeAudioMode("noise-cancel"));
            QVERIFY(!hid.saveNativePreset(1));
            QVERIFY(!hid.loadNativePreset(1));
            QVERIFY(!hid.nativePtzJog(1, 1.0f));
            QVERIFY(!hid.nativePtzVector(0.0f, 0.0f, 0.0f));
            QVERIFY(!hid.setNativeFocusMetering(2, 10, 10));
        }
        // Backend construction must not depend on the HID node either way.
        Backend backend;
        QVERIFY(backend.cameraDevice() != nullptr);
        QVERIFY(backend.cameraDevice()->queryState().contains("available"));
    }
};

QTEST_MAIN(ProCamStudioTests)
#include "procamstudio_tests.moc"
