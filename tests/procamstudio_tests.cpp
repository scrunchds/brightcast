#include "backend.h"
#include "filter.h"
#include "scene.h"
#include "theme.h"
#include "ai/tracker.h"

#include <QPainter>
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
};

QTEST_MAIN(ProCamStudioTests)
#include "procamstudio_tests.moc"
