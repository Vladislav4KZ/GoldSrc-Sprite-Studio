#include <QtTest/QtTest>
#include <QCoreApplication>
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
    widget.show();
    QCoreApplication::processEvents();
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
    QStandardPaths::setTestModeEnabled(true);
    QSettings().clear();
    TranslationManager::instance().initialize();
    TranslationManager::instance().setLanguage(QStringLiteral("en"));
    ThemeManager::instance().setThemeMode(ThemeMode::Light);
    ThemeManager::instance().initialize();
}

void TestGui::testWorkspaceDocksFitAndThemes() {
    MainWindow win;
    QVERIFY(showWidgetForTest(win));
    QTest::qWait(60);

    // Verify all 5 docks exist and are visible
    const auto docks = win.findChildren<QDockWidget*>();
    QVERIFY(docks.size() >= 5);
    for (auto* d : docks) {
        QVERIFY2(d->isVisible(), qPrintable(d->objectName()));
    }

    // Verify menus and toolbar
    QVERIFY(win.menuBar()->actions().size() == 11);
    QVERIFY(win.findChild<QToolBar*>() != nullptr);

    // Verify canvas fitted initial 64x64 sprite cleanly (not stuck at tiny 50%)
    auto* canvas = win.findChild<SpriteCanvasWidget*>();
    QVERIFY(canvas != nullptr);
    QVERIFY2(canvas->zoomFactor() >= 4.0,
             qPrintable(QStringLiteral("Expected initial zoom >= 4.0, got %1").arg(canvas->zoomFactor())));

    // Populate 3 visually rich frames on the active document
    SpriteDocument* doc = canvas->document();
    QVERIFY(doc != nullptr);
    paintSampleSpriteFrame(doc, 0, 0);
    doc->addEmptyFrame(0);
    paintSampleSpriteFrame(doc, 1, 1);
    doc->addEmptyFrame(1);
    paintSampleSpriteFrame(doc, 2, 2);
    doc->setCurrentFrameIndex(0);
    doc->setPrimaryColorIndex(224);
    doc->setSecondaryColorIndex(255);
    QTest::qWait(40);

    // Capture Light + English
    ThemeManager::instance().setThemeMode(ThemeMode::Light);
    TranslationManager::instance().setLanguage(QStringLiteral("en"));
    maybeCapture(&win, QStringLiteral("main_light_en.png"));

    // Switch to Dark + English and verify state + capture
    ThemeManager::instance().setThemeMode(ThemeMode::Dark);
    QVERIFY(ThemeManager::instance().isDarkActive());
    maybeCapture(&win, QStringLiteral("main_dark_en.png"));

    // Switch to Russian + Dark and verify menu text updated + capture
    QVERIFY(TranslationManager::instance().setLanguage(QStringLiteral("ru")));
    QCOMPARE(win.menuBar()->actions().first()->text(), QStringLiteral("&Файл"));
    maybeCapture(&win, QStringLiteral("main_dark_ru.png"));

    // Restore English + avoid unsaved modal on close
    QVERIFY(TranslationManager::instance().setLanguage(QStringLiteral("en")));
    QSettings().setValue(keys::kConfirmUnsaved, false);
    win.close();
}

void TestGui::testInteractiveEditsSaveAndDialogs() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString sprPath = tmp.filePath(QStringLiteral("sample_ui.spr"));

    ThemeManager::instance().setThemeMode(ThemeMode::Dark);
    MainWindow win;
    QVERIFY(showWidgetForTest(win));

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

    // Instantiate PreferencesDialog and AboutDialog non-blockingly and capture Preferences
    QSettings().setValue(keys::kConfirmUnsaved, true);
    ShortcutManager shortcuts;
    PreferencesDialog prefs(&shortcuts, &win);
    QVERIFY(showWidgetForTest(prefs));
    maybeCapture(&prefs, QStringLiteral("preferences_dark.png"));
    prefs.close();

    AboutDialog about(&win);
    QVERIFY(showWidgetForTest(about));
    maybeCapture(&about, QStringLiteral("about_dark.png"));
    about.close();

    QSettings().setValue(keys::kConfirmUnsaved, false);
    win.close();
}

void TestGui::testZoomedCanvasScrollbarsAndCustomColors() {
    ThemeManager::instance().setThemeMode(ThemeMode::Dark);
    TranslationManager::instance().setLanguage(QStringLiteral("en"));

    MainWindow win;
    QVERIFY(showWidgetForTest(win));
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

    // Custom FG/BG colors should NOT change the document palette until Save / Generate Palette
    const auto origPal = doc->sprite().palette;
    const QColor customFg(33, 240, 115);
    const QColor customBg(210, 45, 190);
    doc->setPrimaryColor(customFg);
    doc->setSecondaryColor(customBg);
    QVERIFY(doc->hasCustomPrimaryColor());
    QVERIFY(doc->hasCustomSecondaryColor());
    QCOMPARE(doc->sprite().palette, origPal);

    maybeCapture(&win, QStringLiteral("main_zoom_scroll_dark.png"));

    // Generate Palette should fold custom FG/BG into the palette
    doc->regeneratePaletteFromContent(true);
    QVERIFY(!doc->hasCustomPrimaryColor());
    QVERIFY(!doc->hasCustomSecondaryColor());

    QSettings().setValue(keys::kConfirmUnsaved, false);
    win.close();
}

QTEST_MAIN(TestGui)
#include "test_gui.moc"
