#include "backend.h"
#include "filter.h"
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

    void digitalZoomClampsToPixyRange()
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
};

QTEST_MAIN(ProCamStudioTests)
#include "procamstudio_tests.moc"
