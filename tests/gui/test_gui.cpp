#include <QtTest/QtTest>
#include <QApplication>
#include <QCoreApplication>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <QWidget>
#include <QDir>
#include <QDockWidget>
#include <QMenuBar>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QTabBar>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>

#include "app/Application.h"
#include "app/SettingsKeys.h"
#include "core/document/SpriteDocument.h"
#include "editor/canvas/SpriteCanvasWidget.h"
#include "editor/tools/DrawingTools.h"
#include "io/spr/SprReader.h"
#include "localization/TranslationManager.h"
#include "themes/ThemeManager.h"
#include "ui/commands/ShortcutManager.h"
#include "ui/dialogs/AboutDialog.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/preferences/PreferencesDialog.h"

using namespace gss;

namespace {

void logTestProgress(const char* message) {
    std::fprintf(stderr, "[test_gui] %s\n", message);
    std::fflush(stderr);
}

void paintSampleSpriteFrame(SpriteDocument* doc, int frameIdx, int variant) {
    const SpriteSubFrame* sub = doc->sprite().displayFrameAt(frameIdx);
    if (!sub) return;
    std::vector<uint8_t> oldPx = sub->pixels;
    std::vector<uint8_t> newPx = sub->pixels;

    const int w = sub->width;
    const int h = sub->height;
    const uint8_t rim = static_cast<uint8_t>(200 + (variant * 8) % 40);
    const uint8_t core = static_cast<uint8_t>(220 + (variant * 10) % 30);
    const uint8_t glow = static_cast<uint8_t>(160 + (variant * 6) % 40);

    DrawingTools::drawRectangle(newPx, w, h, QRect(10, 10, w - 20, h - 20), 2, rim, false);
    DrawingTools::drawRectangle(newPx, w, h, QRect(18 + variant * 2, 18, 28 - variant * 2, 28), 1, glow, true);
    DrawingTools::drawLine(newPx, w, h, QPoint(8, 8), QPoint(w - 9, h - 9), 2, core);
    DrawingTools::drawLine(newPx, w, h, QPoint(w - 9, 8), QPoint(8, h - 9), 2, core);

    doc->commitFramePixels(frameIdx, std::move(oldPx), std::move(newPx), QStringLiteral("Paint Sample"));
}

void maybeCapture(QWidget* widget, const QString& fileName) {
    const QByteArray envDir = qgetenv("GSS_CAPTURE_DIR");
    if (envDir.isEmpty() || !widget) return;
    QDir dir(QString::fromUtf8(envDir));
    dir.mkpath(QStringLiteral("."));
    QTest::qWait(80);
    widget->grab().save(dir.filePath(fileName));
}

bool showWidgetForTest(QWidget& widget) {
    logTestProgress("showWidgetForTest: before widget.show()");
    widget.show();
    logTestProgress("showWidgetForTest: after widget.show()");
    QCoreApplication::processEvents();
    logTestProgress("showWidgetForTest: after processEvents()");
    return widget.isVisible();
}

} // namespace

class TestGui : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void testWorkspaceDocksFitAndThemes();
    void testInteractiveEditsSaveAndDialogs();
    void testZoomedCanvasScrollbarsAndCustomColors();
};

void TestGui::initTestCase() {
    logTestProgress("initTestCase: begin");
    QStandardPaths::setTestModeEnabled(true);
    QSettings settings;
    QVERIFY2(settings.status() == QSettings::NoError,
             qPrintable(QStringLiteral("QSettings unavailable: %1").arg(settings.fileName())));
    settings.clear();
    settings.sync();
    QVERIFY2(settings.status() == QSettings::NoError,
             qPrintable(QStringLiteral("Failed to initialize test settings: %1").arg(settings.fileName())));
    logTestProgress("initTestCase: settings cleared");
    TranslationManager::instance().initialize();
    logTestProgress("initTestCase: translations initialized");
    TranslationManager::instance().setLanguage(QStringLiteral("en"));
    ThemeManager::instance().setThemeMode(ThemeMode::Light);
    ThemeManager::instance().initialize();
    logTestProgress("initTestCase: theme initialized; complete");
}

void TestGui::testWorkspaceDocksFitAndThemes() {
    logTestProgress("testWorkspaceDocksFitAndThemes: begin");
    MainWindow win;
    logTestProgress("testWorkspaceDocksFitAndThemes: MainWindow constructed");
    QVERIFY(showWidgetForTest(win));
    logTestProgress("testWorkspaceDocksFitAndThemes: MainWindow shown");
    QTest::qWait(60);

    logTestProgress("testWorkspaceDocksFitAndThemes: initial wait complete");

    // Verify all 5 docks exist and are visible.
    const auto docks = win.findChildren<QDockWidget*>();
    QVERIFY(docks.size() >= 5);
    for (auto* d : docks) {
        QVERIFY2(d->isVisible(), qPrintable(d->objectName()));
    }
    logTestProgress("testWorkspaceDocksFitAndThemes: docks verified");

    // Collect all layout values before asserting so a failed check still leaves
    // enough information in the CI log to identify the failing condition.
    const int menuActionCount = win.menuBar()->actions().size();
    auto* toolBar = win.findChild<QToolBar*>();
    auto* canvas = win.findChild<SpriteCanvasWidget*>();
    const QSize canvasSize = canvas ? canvas->size() : QSize();
    const double initialZoom = canvas ? canvas->zoomFactor() : 0.0;
    std::fprintf(stderr,
                 "[test_gui] initial layout: menu_actions=%d toolbar=%s canvas=%s "
                 "canvas_size=%dx%d initial_zoom=%.3f\n",
                 menuActionCount,
                 toolBar ? "present" : "missing",
                 canvas ? "present" : "missing",
                 canvasSize.width(), canvasSize.height(), initialZoom);
    std::fflush(stderr);

    QVERIFY2(menuActionCount == 11,
             qPrintable(QStringLiteral("Expected 11 top-level menu actions, got %1")
                            .arg(menuActionCount)));
    logTestProgress("testWorkspaceDocksFitAndThemes: menu bar verified");

    QVERIFY2(toolBar != nullptr, "MainWindow has no QToolBar");
    logTestProgress("testWorkspaceDocksFitAndThemes: toolbar verified");

    // Verify canvas fitted initial 64x64 sprite cleanly (not stuck at tiny 50%)
    QVERIFY2(canvas != nullptr, "MainWindow has no SpriteCanvasWidget");
    logTestProgress("testWorkspaceDocksFitAndThemes: canvas found");

    SpriteDocument* doc = canvas->document();
    QVERIFY2(doc != nullptr, "Canvas has no sprite document");
    const SpriteSubFrame* initialFrame = doc->currentFrame();
    QVERIFY2(initialFrame != nullptr, "Sprite document has no current frame");

    // The available window size differs between headless platform plugins.
    // Verify fitToWindow() against the actual canvas size instead of assuming
    // that every CI runner can provide at least 4x zoom.
    const double availableWidth = std::max(32.0, static_cast<double>(canvasSize.width()) - 48.0);
    const double availableHeight = std::max(32.0, static_cast<double>(canvasSize.height()) - 48.0);
    double expectedZoom = std::min(availableWidth / initialFrame->width,
                                  availableHeight / initialFrame->height);
    if (expectedZoom >= 2.0) {
        expectedZoom = std::floor(expectedZoom);
    }
    expectedZoom = std::clamp(expectedZoom, 0.25, 32.0);

    std::fprintf(stderr,
                 "[test_gui] expected fit: frame_size=%dx%d expected_zoom=%.3f actual_zoom=%.3f\n",
                 initialFrame->width, initialFrame->height, expectedZoom, initialZoom);
    std::fflush(stderr);
    QVERIFY2(std::abs(initialZoom - expectedZoom) < 0.001,
             qPrintable(QStringLiteral("Expected fit zoom %1 for canvas %2x%3, got %4")
                            .arg(expectedZoom)
                            .arg(canvasSize.width())
                            .arg(canvasSize.height())
                            .arg(initialZoom)));
    logTestProgress("testWorkspaceDocksFitAndThemes: canvas layout verified");

    // Populate 3 visually rich frames on the active document
    paintSampleSpriteFrame(doc, 0, 0);
    doc->addEmptyFrame(0);
    paintSampleSpriteFrame(doc, 1, 1);
    doc->addEmptyFrame(1);
    paintSampleSpriteFrame(doc, 2, 2);
    doc->setCurrentFrameIndex(0);
    doc->setPrimaryColorIndex(224);
    doc->setSecondaryColorIndex(255);
    QTest::qWait(40);
    logTestProgress("testWorkspaceDocksFitAndThemes: sample frames populated");

    // Capture Light + English
    ThemeManager::instance().setThemeMode(ThemeMode::Light);
    TranslationManager::instance().setLanguage(QStringLiteral("en"));
    maybeCapture(&win, QStringLiteral("main_light_en.png"));
    logTestProgress("testWorkspaceDocksFitAndThemes: light theme captured");

    // Switch to Dark + English and verify state + capture
    ThemeManager::instance().setThemeMode(ThemeMode::Dark);
    QVERIFY(ThemeManager::instance().isDarkActive());
    maybeCapture(&win, QStringLiteral("main_dark_en.png"));
    logTestProgress("testWorkspaceDocksFitAndThemes: dark theme captured");

    // Switch to Russian + Dark and verify menu text updated + capture
    QVERIFY(TranslationManager::instance().setLanguage(QStringLiteral("ru")));
    QCOMPARE(win.menuBar()->actions().first()->text(), QStringLiteral("&Файл"));
    maybeCapture(&win, QStringLiteral("main_dark_ru.png"));
    logTestProgress("testWorkspaceDocksFitAndThemes: Russian UI verified");

    // Restore English + avoid unsaved modal on close
    QVERIFY(TranslationManager::instance().setLanguage(QStringLiteral("en")));
    QSettings().setValue(keys::kConfirmUnsaved, false);
    logTestProgress("testWorkspaceDocksFitAndThemes: before MainWindow close");
    win.close();
    logTestProgress("testWorkspaceDocksFitAndThemes: complete");
}

void TestGui::testInteractiveEditsSaveAndDialogs() {
    logTestProgress("testInteractiveEditsSaveAndDialogs: begin");
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString sprPath = tmp.filePath(QStringLiteral("sample_ui.spr"));

    ThemeManager::instance().setThemeMode(ThemeMode::Dark);
    MainWindow win;
    logTestProgress("testInteractiveEditsSaveAndDialogs: MainWindow constructed");
    QVERIFY(showWidgetForTest(win));
    logTestProgress("testInteractiveEditsSaveAndDialogs: MainWindow shown");

    auto* canvas = win.findChild<SpriteCanvasWidget*>();
    QVERIFY(canvas != nullptr);
    SpriteDocument* doc = canvas->document();
    QVERIFY(doc != nullptr);

    paintSampleSpriteFrame(doc, 0, 0);
    doc->duplicateFrame(0);
    QCOMPARE(doc->frameCount(), 2);

    // Undo and redo frame duplication
    doc->undoStack()->undo();
    QCOMPARE(doc->frameCount(), 1);
    doc->undoStack()->redo();
    QCOMPARE(doc->frameCount(), 2);

    // Save to disk and reload via SprReader
    QString err;
    QVERIFY2(doc->saveToFile(sprPath, &err), qPrintable(err));
    QVERIFY(!doc->isModified());

    SprReadResult loaded = SprReader::readFromFile(sprPath);
    QVERIFY2(loaded.ok, qPrintable(loaded.errorMessage));
    QCOMPARE(loaded.sprite.totalDisplayFrames(), 2);
    logTestProgress("testInteractiveEditsSaveAndDialogs: save and reload verified");

    // Instantiate PreferencesDialog and AboutDialog non-blockingly and capture Preferences
    QSettings().setValue(keys::kConfirmUnsaved, true);
    ShortcutManager shortcuts;
    PreferencesDialog prefs(&shortcuts, &win);
    logTestProgress("testInteractiveEditsSaveAndDialogs: PreferencesDialog constructed");
    QVERIFY(showWidgetForTest(prefs));
    logTestProgress("testInteractiveEditsSaveAndDialogs: PreferencesDialog shown");
    maybeCapture(&prefs, QStringLiteral("preferences_dark.png"));
    prefs.close();
    logTestProgress("testInteractiveEditsSaveAndDialogs: PreferencesDialog closed");

    AboutDialog about(&win);
    logTestProgress("testInteractiveEditsSaveAndDialogs: AboutDialog constructed");
    QVERIFY(showWidgetForTest(about));
    logTestProgress("testInteractiveEditsSaveAndDialogs: AboutDialog shown");
    maybeCapture(&about, QStringLiteral("about_dark.png"));
    about.close();
    logTestProgress("testInteractiveEditsSaveAndDialogs: AboutDialog closed");

    QSettings().setValue(keys::kConfirmUnsaved, false);
    logTestProgress("testInteractiveEditsSaveAndDialogs: before MainWindow close");
    win.close();
    logTestProgress("testInteractiveEditsSaveAndDialogs: complete");
}

void TestGui::testZoomedCanvasScrollbarsAndCustomColors() {
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: begin");
    ThemeManager::instance().setThemeMode(ThemeMode::Dark);
    TranslationManager::instance().setLanguage(QStringLiteral("en"));

    MainWindow win;
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: MainWindow constructed");
    QVERIFY(showWidgetForTest(win));
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: MainWindow shown");
    QTest::qWait(60);

    auto* canvas = win.findChild<SpriteCanvasWidget*>();
    QVERIFY(canvas != nullptr);
    SpriteDocument* doc = canvas->document();
    QVERIFY(doc != nullptr);

    paintSampleSpriteFrame(doc, 0, 0);

    // At initial fit-to-window zoom, scrollbars should not overflow unnecessarily
    QScrollBar* hBar = canvas->horizontalScrollBar();
    QScrollBar* vBar = canvas->verticalScrollBar();
    QVERIFY(hBar != nullptr);
    QVERIFY(vBar != nullptr);

    // Zoom way in so the 64x64 sprite exceeds the viewport in both axes
    canvas->setZoomFactor(24.0);
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: zoom changed");
    QTest::qWait(50);

    QVERIFY2(hBar->isVisible(), "Expected horizontal scrollbar when zoomed to 24x");
    QVERIFY2(vBar->isVisible(), "Expected vertical scrollbar when zoomed to 24x");
    QVERIFY(hBar->maximum() > 0);
    QVERIFY(vBar->maximum() > 0);

    const QPointF beforePan = canvas->panOffset();
    hBar->setValue(0);
    vBar->setValue(0);
    QTest::qWait(30);
    QVERIFY(canvas->panOffset() != beforePan);
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: scrollbars and pan verified");

    // Custom FG/BG colors should NOT change the document palette until Save / Generate Palette
    const auto origPal = doc->sprite().palette;
    const QColor customFg(33, 240, 115);
    const QColor customBg(210, 45, 190);
    doc->setPrimaryColor(customFg);
    doc->setSecondaryColor(customBg);
    QVERIFY(doc->hasCustomPrimaryColor());
    QVERIFY(doc->hasCustomSecondaryColor());
    QCOMPARE(doc->sprite().palette, origPal);
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: custom colors verified");

    maybeCapture(&win, QStringLiteral("main_zoom_scroll_dark.png"));

    // Generate Palette should fold custom FG/BG into the palette
    doc->regeneratePaletteFromContent(true);
    QVERIFY(!doc->hasCustomPrimaryColor());
    QVERIFY(!doc->hasCustomSecondaryColor());
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: palette regeneration verified");

    QSettings().setValue(keys::kConfirmUnsaved, false);
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: before MainWindow close");
    win.close();
    logTestProgress("testZoomedCanvasScrollbarsAndCustomColors: complete");
}

int main(int argc, char* argv[]) {
    // Keep QtTest's stdout output visible when CTest captures it in CI.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    // Use an isolated INI settings store so the tests never touch user settings.
    QTemporaryDir settingsDir;
    if (!settingsDir.isValid()) {
        logTestProgress("main: failed to create temporary settings directory");
        return 1;
    }
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());

    const QByteArray qpaPlatform = qgetenv("QT_QPA_PLATFORM");
    std::fprintf(stderr, "[test_gui] main: before QApplication (QT_QPA_PLATFORM=%s)\n",
                 qpaPlatform.constData());
    std::fflush(stderr);

    // Match the application identity used by the production executable.
    gss::Application app(argc, argv);
    logTestProgress("main: QApplication constructed");

    TestGui test;
    logTestProgress("main: TestGui instance constructed");
    logTestProgress("main: before QTest::qExec");
    const int result = QTest::qExec(&test, argc, argv);
    logTestProgress("main: QTest::qExec returned");
    return result;
}

#include "test_gui.moc"
