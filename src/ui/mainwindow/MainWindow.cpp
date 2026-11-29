#include "MainWindow.h"
#include "../../app/SettingsKeys.h"
#include "../../core/palette/ColorQuantizer.h"
#include "../../core/palette/PaletteUtils.h"
#include "../../core/sprite/SpriteRenderer.h"
#include "../../io/image/ImageIO.h"
#include "../../io/spr/SprReader.h"
#include "../../localization/TranslationManager.h"
#include "../../platform/PlatformIntegration.h"
#include "../../themes/ThemeManager.h"
#include "../dialogs/AboutDialog.h"
#include "../dialogs/ExportDialog.h"
#include "../dialogs/ImportImageDialog.h"
#include "../dialogs/NewSpriteDialog.h"
#include "../dialogs/ResizeDialog.h"
#include "../preferences/PreferencesDialog.h"
#include "../widgets/IconHelper.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QProgressDialog>
#include <QSettings>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <algorithm>
#include <cmath>

namespace gss {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setAcceptDrops(true);
    setDockOptions(QMainWindow::AnimatedDocks |
                   QMainWindow::AllowNestedDocks |
                   QMainWindow::AllowTabbedDocks);

    m_anim = new AnimationController(this);
    m_shortcuts = new ShortcutManager(this);

    // Central document tabs + canvas
    auto* central = new QWidget(this);
    auto* centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    m_tabBar = new QTabBar(central);
    m_tabBar->setTabsClosable(true);
    m_tabBar->setMovable(true);
    m_tabBar->setExpanding(false);
    m_tabBar->setDocumentMode(true);

    m_canvas = new SpriteCanvasWidget(central);
    centralLayout->addWidget(m_tabBar);
    centralLayout->addWidget(m_canvas, 1);
    setCentralWidget(central);

    createDocks();
    createActionsAndMenus();
    createToolBar();
    createStatusBar();

    // Capture default dock layout before restoring persisted user layout
    resize(1360, 860);
    resizeDocks({m_toolsDock, m_framesDock}, {108, 170}, Qt::Horizontal);
    resizeDocks({m_propsDock, m_paletteDock}, {445, 230}, Qt::Vertical);
    resizeDocks({m_timelineDock}, {122}, Qt::Vertical);
    m_defaultWorkspaceState = saveState();

    m_shortcuts->loadFromSettings();
    applyStoredSettings();

    QSettings settings;
    if (settings.contains(keys::kWindowGeometry)) {
        restoreGeometry(settings.value(keys::kWindowGeometry).toByteArray());
    }
    if (settings.contains(keys::kWindowState)) {
        restoreState(settings.value(keys::kWindowState).toByteArray());
    }

    connect(m_tabBar, &QTabBar::currentChanged, this, &MainWindow::onTabChanged);
    connect(m_tabBar, &QTabBar::tabCloseRequested, this, &MainWindow::closeDocumentAt);
    connect(m_tabBar, &QTabBar::tabMoved, this, [this](int from, int to) {
        if (from >= 0 && to >= 0 && from < static_cast<int>(m_documents.size()) &&
            to < static_cast<int>(m_documents.size())) {
            SpriteDocument* doc = m_documents[from];
            m_documents.erase(m_documents.begin() + from);
            m_documents.insert(m_documents.begin() + to, doc);
        }
    });

    connect(m_canvas, &SpriteCanvasWidget::zoomChanged, this, [this](double) {
        updateStatusBarInfo();
    });
    connect(m_canvas, &SpriteCanvasWidget::hoverPixelChanged, this, &MainWindow::updateStatusBarInfo);
    connect(m_canvas, &SpriteCanvasWidget::statusMessageRequested, this, [this](const QString& msg) {
        statusBar()->showMessage(msg, 3000);
    });

    connect(m_toolBox, &ToolBoxWidget::toolSelected, m_canvas, &SpriteCanvasWidget::setActiveTool);
    connect(m_toolBox, &ToolBoxWidget::brushSizeChanged, m_canvas, &SpriteCanvasWidget::setBrushSize);
    connect(m_frameList, &FrameListWidget::importFrameRequested, this, [this]() { importImagesDialog(); });

    connect(m_paletteWidget, &PaletteWidget::loadPaletteRequested, m_actLoadPal, &QAction::trigger);
    connect(m_paletteWidget, &PaletteWidget::savePaletteRequested, m_actSavePal, &QAction::trigger);
    connect(m_paletteWidget, &PaletteWidget::generatePaletteRequested, m_actGenPalAll, &QAction::trigger);

    connect(&TranslationManager::instance(), &TranslationManager::languageChanged, this, &MainWindow::retranslateUi);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &MainWindow::refreshIcons);

    connect(m_anim, &AnimationController::playingChanged, this, [this](bool playing) {
        m_actPlayPause->setIcon(IconHelper::icon(playing ? QStringLiteral("pause") : QStringLiteral("play"), this));
    });
    connect(m_anim, &AnimationController::loopingChanged, m_actLoop, &QAction::setChecked);

    // Start with one ready-to-edit empty sprite document
    auto* initialDoc = new SpriteDocument(SpriteData::createEmpty(), QString(), this);
    initialDoc->setUntitledName(QStringLiteral("Untitled %1.spr").arg(m_untitledCounter++));
    addDocument(initialDoc);

    retranslateUi();
    refreshIcons();
    updateActionStates();
}

MainWindow::~MainWindow() {
    // Closed documents may still be awaiting deleteLater() when the window is
    // destroyed. Their undo stacks emit signals from their destructors, so
    // disconnect them before QWidget starts deleting the child widgets.
    for (SpriteDocument* doc : findChildren<SpriteDocument*>()) {
        disconnect(doc, nullptr, this, nullptr);
        disconnect(doc->undoStack(), nullptr, this, nullptr);
    }
}

void MainWindow::createDocks() {
    m_toolsDock = new QDockWidget(this);
    m_toolsDock->setObjectName(QStringLiteral("dockTools"));
    m_toolBox = new ToolBoxWidget(m_toolsDock);
    m_toolsDock->setWidget(m_toolBox);
    m_toolsDock->setMaximumWidth(150);
    addDockWidget(Qt::LeftDockWidgetArea, m_toolsDock);

    m_framesDock = new QDockWidget(this);
    m_framesDock->setObjectName(QStringLiteral("dockFrames"));
    m_frameList = new FrameListWidget(m_framesDock);
    m_framesDock->setWidget(m_frameList);
    addDockWidget(Qt::LeftDockWidgetArea, m_framesDock);
    splitDockWidget(m_toolsDock, m_framesDock, Qt::Horizontal);

    m_propsDock = new QDockWidget(this);
    m_propsDock->setObjectName(QStringLiteral("dockProperties"));
    m_propsPanel = new PropertiesPanelWidget(m_propsDock);
    m_propsDock->setWidget(m_propsPanel);
    addDockWidget(Qt::RightDockWidgetArea, m_propsDock);

    m_paletteDock = new QDockWidget(this);
    m_paletteDock->setObjectName(QStringLiteral("dockPalette"));
    m_paletteWidget = new PaletteWidget(m_paletteDock);
    m_paletteDock->setWidget(m_paletteWidget);
    addDockWidget(Qt::RightDockWidgetArea, m_paletteDock);

    m_timelineDock = new QDockWidget(this);
    m_timelineDock->setObjectName(QStringLiteral("dockTimeline"));
    m_timeline = new TimelineWidget(m_anim, m_timelineDock);
    m_timelineDock->setWidget(m_timeline);
    addDockWidget(Qt::BottomDockWidgetArea, m_timelineDock);
}

void MainWindow::createActionsAndMenus() {
    auto reg = [this](QAction*& act, const QString& id, const QString& cat, const QString& key,
                      const QKeySequence& shortcut, auto slot) {
        act = new QAction(this);
        m_shortcuts->registerAction(id, cat, key, shortcut, act);
        connect(act, &QAction::triggered, this, slot);
    };
    auto regTarget = [this](QAction*& act, const QString& id, const QString& cat, const QString& key,
                            const QKeySequence& shortcut, auto* target, auto slot) {
        act = new QAction(this);
        m_shortcuts->registerAction(id, cat, key, shortcut, act);
        connect(act, &QAction::triggered, target, slot);
    };

    const QString catFile = QStringLiteral("menu.file");
    const QString catEdit = QStringLiteral("menu.edit");
    const QString catView = QStringLiteral("menu.view");
    const QString catSprite = QStringLiteral("menu.sprite");
    const QString catFrame = QStringLiteral("menu.frame");
    const QString catImage = QStringLiteral("menu.image");
    const QString catAnim = QStringLiteral("menu.animation");
    const QString catPal = QStringLiteral("menu.palette");
    const QString catTools = QStringLiteral("menu.tools");
    const QString catWin = QStringLiteral("menu.window");

    // File
    reg(m_actNew, QStringLiteral("file.new"), catFile, QStringLiteral("action.new"), QKeySequence::New, &MainWindow::newSprite);
    reg(m_actOpen, QStringLiteral("file.open"), catFile, QStringLiteral("action.open"), QKeySequence::Open, &MainWindow::openSpriteDialog);
    reg(m_actSave, QStringLiteral("file.save"), catFile, QStringLiteral("action.save"), QKeySequence::Save, &MainWindow::saveCurrentSprite);
    reg(m_actSaveAs, QStringLiteral("file.save_as"), catFile, QStringLiteral("action.save_as"), QKeySequence(QStringLiteral("Ctrl+Shift+S")), &MainWindow::saveCurrentSpriteAs);
    reg(m_actRevert, QStringLiteral("file.revert"), catFile, QStringLiteral("action.revert"), QKeySequence(), &MainWindow::revertCurrentSprite);
    reg(m_actCloseTab, QStringLiteral("file.close_tab"), catFile, QStringLiteral("action.close_tab"), QKeySequence::Close, [this]() {
        closeDocumentAt(m_tabBar->currentIndex());
    });
    reg(m_actCloseAll, QStringLiteral("file.close_all"), catFile, QStringLiteral("action.close_all"), QKeySequence(), &MainWindow::closeAllDocuments);
    reg(m_actImportImages, QStringLiteral("file.import_images"), catFile, QStringLiteral("action.import_images"), QKeySequence(QStringLiteral("Ctrl+I")), [this]() {
        importImagesDialog();
    });
    reg(m_actImportSheet, QStringLiteral("file.import_sheet"), catFile, QStringLiteral("action.import_sheet"), QKeySequence(), [this]() {
        importSpriteSheetDialog();
    });
    reg(m_actExport, QStringLiteral("file.export"), catFile, QStringLiteral("action.export"), QKeySequence(QStringLiteral("Ctrl+E")), [this]() {
        exportDialog(false);
    });
    reg(m_actExportSheet, QStringLiteral("file.export_sheet"), catFile, QStringLiteral("action.export_sheet"), QKeySequence(), [this]() {
        exportDialog(true);
    });
    reg(m_actPrefs, QStringLiteral("file.preferences"), catFile, QStringLiteral("action.preferences"), QKeySequence::Preferences, &MainWindow::openPreferences);
    reg(m_actExit, QStringLiteral("file.exit"), catFile, QStringLiteral("action.exit"), QKeySequence::Quit, &QWidget::close);

    // Edit
    reg(m_actUndo, QStringLiteral("edit.undo"), catEdit, QStringLiteral("action.undo"), QKeySequence::Undo, [this]() {
        if (auto* d = currentDocument()) d->undoStack()->undo();
    });
    reg(m_actRedo, QStringLiteral("edit.redo"), catEdit, QStringLiteral("action.redo"), QKeySequence(QStringLiteral("Ctrl+Y")), [this]() {
        if (auto* d = currentDocument()) d->undoStack()->redo();
    });
    reg(m_actCut, QStringLiteral("edit.cut"), catEdit, QStringLiteral("action.cut"), QKeySequence::Cut, [this]() {
        if (auto* d = currentDocument()) m_clipboard = d->cutSelection();
    });
    reg(m_actCopy, QStringLiteral("edit.copy"), catEdit, QStringLiteral("action.copy"), QKeySequence::Copy, [this]() {
        if (auto* d = currentDocument()) m_clipboard = d->copySelection();
    });
    reg(m_actPaste, QStringLiteral("edit.paste"), catEdit, QStringLiteral("action.paste"), QKeySequence::Paste, [this]() {
        if (auto* d = currentDocument(); d && m_clipboard.valid) d->pastePixels(m_clipboard, 0, 0);
    });
    reg(m_actClearSel, QStringLiteral("edit.clear"), catEdit, QStringLiteral("action.clear_selection"), QKeySequence(Qt::Key_Delete), [this]() {
        if (auto* d = currentDocument()) {
            if (!d->selectionRect().isNull()) {
                d->clearSelectionPixels();
            } else if (d->frameCount() > 1) {
                d->deleteFrames(d->selectedFrames());
            }
        }
    });
    reg(m_actSelectAll, QStringLiteral("edit.select_all"), catEdit, QStringLiteral("action.select_all"), QKeySequence::SelectAll, [this]() {
        if (auto* d = currentDocument()) d->selectAll();
    });
    reg(m_actDeselect, QStringLiteral("edit.deselect"), catEdit, QStringLiteral("action.deselect"), QKeySequence(QStringLiteral("Ctrl+D")), [this]() {
        if (auto* d = currentDocument()) d->clearSelection();
    });

    // View
    regTarget(m_actZoomIn, QStringLiteral("view.zoom_in"), catView, QStringLiteral("action.zoom_in"), QKeySequence(Qt::Key_Plus), m_canvas, &SpriteCanvasWidget::zoomIn);
    regTarget(m_actZoomOut, QStringLiteral("view.zoom_out"), catView, QStringLiteral("action.zoom_out"), QKeySequence(Qt::Key_Minus), m_canvas, &SpriteCanvasWidget::zoomOut);
    regTarget(m_actZoom100, QStringLiteral("view.zoom_100"), catView, QStringLiteral("action.zoom_100"), QKeySequence(QStringLiteral("Ctrl+1")), m_canvas, &SpriteCanvasWidget::zoomReset);
    regTarget(m_actZoomFit, QStringLiteral("view.zoom_fit"), catView, QStringLiteral("action.zoom_fit"), QKeySequence(Qt::Key_Home), m_canvas, &SpriteCanvasWidget::fitToWindow);

    reg(m_actGrid, QStringLiteral("view.grid"), catView, QStringLiteral("view.pixel_grid"), QKeySequence(QStringLiteral("Ctrl+G")), [this](bool checked) {
        m_canvas->setShowPixelGrid(checked);
    });
    m_actGrid->setCheckable(true);
    m_actGrid->setChecked(true);

    reg(m_actBounds, QStringLiteral("view.bounds"), catView, QStringLiteral("view.image_bounds"), QKeySequence(), [this](bool checked) {
        m_canvas->setShowImageBounds(checked);
    });
    m_actBounds->setCheckable(true);
    m_actBounds->setChecked(true);

    reg(m_actOrigin, QStringLiteral("view.origin"), catView, QStringLiteral("view.origin_crosshair"), QKeySequence(), [this](bool checked) {
        m_canvas->setShowOriginCrosshair(checked);
    });
    m_actOrigin->setCheckable(true);
    m_actOrigin->setChecked(true);

    m_actBgChecker = new QAction(this);
    m_actBgDark = new QAction(this);
    m_actBgLight = new QAction(this);
    m_actBgCustom = new QAction(this);
    auto* bgGroup = new QActionGroup(this);
    for (auto* a : {m_actBgChecker, m_actBgDark, m_actBgLight, m_actBgCustom}) {
        a->setCheckable(true);
        bgGroup->addAction(a);
    }
    m_actBgChecker->setChecked(true);
    connect(m_actBgChecker, &QAction::triggered, this, [this]() { m_canvas->setBackgroundMode(CanvasBackgroundMode::Checkerboard); });
    connect(m_actBgDark, &QAction::triggered, this, [this]() { m_canvas->setBackgroundMode(CanvasBackgroundMode::Dark); });
    connect(m_actBgLight, &QAction::triggered, this, [this]() { m_canvas->setBackgroundMode(CanvasBackgroundMode::Light); });
    connect(m_actBgCustom, &QAction::triggered, this, [this]() {
        const QColor c = QColorDialog::getColor(m_canvas->customBackgroundColor(), this);
        if (c.isValid()) {
            m_canvas->setCustomBackgroundColor(c);
            m_canvas->setBackgroundMode(CanvasBackgroundMode::Custom);
        }
    });

    // Sprite
    reg(m_actRecalcBounds, QStringLiteral("sprite.recalc_bounds"), catSprite, QStringLiteral("prop.recalc_bounds"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) {
            SpriteData copy = d->sprite();
            copy.recalculateBounds();
            d->updateSpriteMetadata(copy.type, copy.texFormat, copy.syncType,
                                    copy.boundingRadius, copy.maxWidth, copy.maxHeight,
                                    copy.beamLength, QStringLiteral("Recalculate Bounds"));
        }
    });

    auto makeFmtAction = [this](QAction*& act, SpriteTexFormat fmt) {
        act = new QAction(this);
        connect(act, &QAction::triggered, this, [this, fmt]() {
            if (auto* d = currentDocument()) {
                const auto& s = d->sprite();
                d->updateSpriteMetadata(s.type, fmt, s.syncType, s.boundingRadius,
                                        s.maxWidth, s.maxHeight, s.beamLength,
                                        QStringLiteral("Convert Texture Format"));
            }
        });
    };
    makeFmtAction(m_actFmtNormal, SpriteTexFormat::Normal);
    makeFmtAction(m_actFmtAdditive, SpriteTexFormat::Additive);
    makeFmtAction(m_actFmtIndexAlpha, SpriteTexFormat::IndexAlpha);
    makeFmtAction(m_actFmtAlphaTest, SpriteTexFormat::AlphaTest);

    // Frame
    reg(m_actAddFrame, QStringLiteral("frame.add"), catFrame, QStringLiteral("frame.add"), QKeySequence(QStringLiteral("Ctrl+Shift+N")), [this]() {
        if (auto* d = currentDocument()) d->addEmptyFrame(d->currentFrameIndex());
    });
    reg(m_actDupFrame, QStringLiteral("frame.duplicate"), catFrame, QStringLiteral("frame.duplicate"), QKeySequence(QStringLiteral("Ctrl+Shift+D")), [this]() {
        if (auto* d = currentDocument()) d->duplicateFrame(d->currentFrameIndex());
    });
    reg(m_actDelFrame, QStringLiteral("frame.delete"), catFrame, QStringLiteral("frame.delete"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) d->deleteFrames(d->selectedFrames());
    });
    reg(m_actMovePrev, QStringLiteral("frame.move_prev"), catFrame, QStringLiteral("frame.move_prev"), QKeySequence(), [this]() {
        if (auto* d = currentDocument(); d && d->currentFrameIndex() > 0) {
            d->moveFrame(d->currentFrameIndex(), d->currentFrameIndex() - 1);
        }
    });
    reg(m_actMoveNext, QStringLiteral("frame.move_next"), catFrame, QStringLiteral("frame.move_next"), QKeySequence(), [this]() {
        if (auto* d = currentDocument(); d && d->currentFrameIndex() + 1 < d->frameCount()) {
            d->moveFrame(d->currentFrameIndex(), d->currentFrameIndex() + 1);
        }
    });
    reg(m_actCenterOrigin, QStringLiteral("frame.center_origin"), catFrame, QStringLiteral("prop.center_origin"), QKeySequence(), [this]() {
        if (auto* d = currentDocument(); d && d->currentFrame()) {
            const auto* sub = d->currentFrame();
            d->updateFrameProperties(d->currentFrameIndex(), -(sub->width / 2), sub->height / 2, d->sprite().displayFrameDuration(d->currentFrameIndex()),
                                     QStringLiteral("Center Frame Origin"));
        }
    });

    // Image
    reg(m_actFlipH, QStringLiteral("image.flip_h"), catImage, QStringLiteral("action.flip_h"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) d->flipFrameHorizontal(d->currentFrameIndex());
    });
    reg(m_actFlipV, QStringLiteral("image.flip_v"), catImage, QStringLiteral("action.flip_v"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) d->flipFrameVertical(d->currentFrameIndex());
    });
    reg(m_actRotCW, QStringLiteral("image.rot_cw"), catImage, QStringLiteral("action.rot_cw"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) d->rotateFrame90CW(d->currentFrameIndex());
    });
    reg(m_actRotCCW, QStringLiteral("image.rot_ccw"), catImage, QStringLiteral("action.rot_ccw"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) d->rotateFrame90CCW(d->currentFrameIndex());
    });
    reg(m_actRot180, QStringLiteral("image.rot_180"), catImage, QStringLiteral("action.rot_180"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) d->rotateFrame180(d->currentFrameIndex());
    });
    reg(m_actCrop, QStringLiteral("image.crop"), catImage, QStringLiteral("action.crop"), QKeySequence(), [this]() {
        if (auto* d = currentDocument(); d && !d->selectionRect().isNull()) {
            d->cropFrameToRect(d->currentFrameIndex(), d->selectionRect());
        }
    });
    reg(m_actResizeCanvas, QStringLiteral("image.resize_canvas"), catImage, QStringLiteral("action.resize_canvas"), QKeySequence(), [this]() {
        auto* d = currentDocument();
        if (!d || !d->currentFrame()) return;
        const auto* sub = d->currentFrame();
        ResizeDialog dlg(ResizeDialog::Mode::Canvas, sub->width, sub->height, this);
        if (dlg.exec() == QDialog::Accepted) {
            const uint8_t fillIdx = (d->sprite().texFormat == SpriteTexFormat::AlphaTest) ? 255 : d->secondaryColorIndex();
            d->resizeFrameCanvas(d->currentFrameIndex(), dlg.targetWidth(), dlg.targetHeight(),
                                 dlg.anchorXOffset(sub->width), dlg.anchorYOffset(sub->height), fillIdx);
        }
    });
    reg(m_actScaleImage, QStringLiteral("image.scale"), catImage, QStringLiteral("action.resize_image"), QKeySequence(), [this]() {
        auto* d = currentDocument();
        if (!d || !d->currentFrame()) return;
        const auto* sub = d->currentFrame();
        ResizeDialog dlg(ResizeDialog::Mode::ScaleImage, sub->width, sub->height, this);
        if (dlg.exec() == QDialog::Accepted) {
            d->scaleFrameImage(d->currentFrameIndex(), dlg.targetWidth(), dlg.targetHeight(), dlg.smoothScaling());
        }
    });

    // Animation
    regTarget(m_actPlayPause, QStringLiteral("anim.play"), catAnim, QStringLiteral("anim.play"), QKeySequence(Qt::Key_Return), m_anim, &AnimationController::togglePlayPause);
    regTarget(m_actStop, QStringLiteral("anim.stop"), catAnim, QStringLiteral("anim.stop"), QKeySequence(), m_anim, &AnimationController::stop);
    regTarget(m_actPrevFrame, QStringLiteral("anim.prev"), catAnim, QStringLiteral("anim.prev"), QKeySequence(Qt::Key_Left), m_anim, &AnimationController::prevFrame);
    regTarget(m_actNextFrame, QStringLiteral("anim.next"), catAnim, QStringLiteral("anim.next"), QKeySequence(Qt::Key_Right), m_anim, &AnimationController::nextFrame);
    regTarget(m_actFirstFrame, QStringLiteral("anim.first"), catAnim, QStringLiteral("anim.first"), QKeySequence(), m_anim, &AnimationController::firstFrame);
    regTarget(m_actLastFrame, QStringLiteral("anim.last"), catAnim, QStringLiteral("anim.last"), QKeySequence(), m_anim, &AnimationController::lastFrame);
    regTarget(m_actLoop, QStringLiteral("anim.loop"), catAnim, QStringLiteral("anim.loop"), QKeySequence(), m_anim, &AnimationController::setLooping);
    m_actLoop->setCheckable(true);
    m_actLoop->setChecked(true);

    // Palette
    reg(m_actLoadPal, QStringLiteral("palette.load"), catPal, QStringLiteral("palette.load"), QKeySequence(), [this]() {
        auto* d = currentDocument();
        if (!d) return;
        const QString file = QFileDialog::getOpenFileName(
            this, trKey(QStringLiteral("palette.load")), QString(),
            QStringLiteral("Palette Files (*.pal *.gpl *.act *.lmp *.bin)"));
        if (file.isEmpty()) return;
        PaletteLoadResult res = PaletteUtils::loadPaletteFile(file);
        if (!res.ok) {
            QMessageBox::warning(this, windowTitle(), res.errorMessage);
            return;
        }
        const auto ans = QMessageBox::question(
            this, trKey(QStringLiteral("palette.load")),
            trKey(QStringLiteral("palette.remap_prompt")),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
        if (ans == QMessageBox::Cancel) return;
        d->replacePalette(res.palette, ans == QMessageBox::Yes, DitherMode::None, QStringLiteral("Load Palette"));
    });
    reg(m_actSavePal, QStringLiteral("palette.save"), catPal, QStringLiteral("palette.save"), QKeySequence(), [this]() {
        auto* d = currentDocument();
        if (!d) return;
        const QString file = QFileDialog::getSaveFileName(
            this, trKey(QStringLiteral("palette.save")), QStringLiteral("palette.pal"),
            QStringLiteral("JASC-PAL (*.pal);;GIMP Palette (*.gpl);;Adobe ACT (*.act);;Raw 768-byte (*.bin)"));
        if (file.isEmpty()) return;
        QString err;
        if (!PaletteUtils::savePaletteFile(file, d->sprite().palette, &err)) {
            QMessageBox::warning(this, windowTitle(), err);
        }
    });
    reg(m_actGenPalFrame, QStringLiteral("palette.gen_frame"), catPal, QStringLiteral("palette.gen_frame"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) {
            d->regeneratePaletteFromContent(false, DitherMode::None, QStringLiteral("Generate Palette from Frame"));
        }
    });
    reg(m_actGenPalAll, QStringLiteral("palette.gen_all"), catPal, QStringLiteral("palette.gen_all"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) {
            d->regeneratePaletteFromContent(true, DitherMode::None, QStringLiteral("Generate Palette from All Frames"));
        }
    });
    reg(m_actPickFg, QStringLiteral("palette.pick_fg"), catPal, QStringLiteral("palette.pick_fg"), QKeySequence(), [this]() {
        auto* d = currentDocument();
        if (!d) return;
        const QColor c = QColorDialog::getColor(d->primaryColor(), this, trKey(QStringLiteral("palette.pick_fg")));
        if (c.isValid()) d->setPrimaryColor(c);
    });
    reg(m_actPickBg, QStringLiteral("palette.pick_bg"), catPal, QStringLiteral("palette.pick_bg"), QKeySequence(), [this]() {
        auto* d = currentDocument();
        if (!d) return;
        const QColor c = QColorDialog::getColor(d->secondaryColor(), this, trKey(QStringLiteral("palette.pick_bg")));
        if (c.isValid()) d->setSecondaryColor(c);
    });
    reg(m_actSwapColors, QStringLiteral("palette.swap"), catPal, QStringLiteral("palette.swap"), QKeySequence(Qt::Key_X), [this]() {
        if (auto* d = currentDocument()) d->swapPrimarySecondaryColors();
    });
    reg(m_actResetPal, QStringLiteral("palette.reset"), catPal, QStringLiteral("palette.reset"), QKeySequence(), [this]() {
        if (auto* d = currentDocument()) {
            d->replacePalette(PaletteUtils::createDefaultPalette(), true, DitherMode::None, QStringLiteral("Reset Default Palette"));
        }
    });

    // Tools
    auto regTool = [&](QAction*& act, const QString& id, const QString& key, const QKeySequence& seq, EditorTool tool) {
        reg(act, id, catTools, key, seq, [this, tool]() {
            m_canvas->setActiveTool(tool);
            m_toolBox->setActiveTool(tool);
        });
        act->setCheckable(true);
    };
    auto* toolMenuGroup = new QActionGroup(this);
    regTool(m_actToolPencil, QStringLiteral("tool.pencil"), QStringLiteral("tool.pencil"), QKeySequence(Qt::Key_B), EditorTool::Pencil);
    regTool(m_actToolEraser, QStringLiteral("tool.eraser"), QStringLiteral("tool.eraser"), QKeySequence(Qt::Key_E), EditorTool::Eraser);
    regTool(m_actToolPicker, QStringLiteral("tool.eyedropper"), QStringLiteral("tool.eyedropper"), QKeySequence(Qt::Key_I), EditorTool::Eyedropper);
    regTool(m_actToolBucket, QStringLiteral("tool.bucket"), QStringLiteral("tool.bucket"), QKeySequence(Qt::Key_G), EditorTool::PaintBucket);
    regTool(m_actToolLine, QStringLiteral("tool.line"), QStringLiteral("tool.line"), QKeySequence(Qt::Key_L), EditorTool::Line);
    regTool(m_actToolRect, QStringLiteral("tool.rect"), QStringLiteral("tool.rect"), QKeySequence(Qt::Key_R), EditorTool::Rectangle);
    regTool(m_actToolFilledRect, QStringLiteral("tool.filled_rect"), QStringLiteral("tool.filled_rect"), QKeySequence(QStringLiteral("Shift+R")), EditorTool::FilledRectangle);
    regTool(m_actToolSelect, QStringLiteral("tool.select"), QStringLiteral("tool.select"), QKeySequence(Qt::Key_M), EditorTool::Selection);
    regTool(m_actToolMove, QStringLiteral("tool.move"), QStringLiteral("tool.move"), QKeySequence(Qt::Key_V), EditorTool::Move);
    regTool(m_actToolCrop, QStringLiteral("tool.crop"), QStringLiteral("tool.crop"), QKeySequence(Qt::Key_C), EditorTool::Crop);
    for (auto* a : {m_actToolPencil, m_actToolEraser, m_actToolPicker, m_actToolBucket, m_actToolLine,
                    m_actToolRect, m_actToolFilledRect, m_actToolSelect, m_actToolMove, m_actToolCrop}) {
        toolMenuGroup->addAction(a);
    }
    m_actToolPencil->setChecked(true);
    connect(m_toolBox, &ToolBoxWidget::toolSelected, this, [this](EditorTool t) {
        switch (t) {
            case EditorTool::Pencil: m_actToolPencil->setChecked(true); break;
            case EditorTool::Eraser: m_actToolEraser->setChecked(true); break;
            case EditorTool::Eyedropper: m_actToolPicker->setChecked(true); break;
            case EditorTool::PaintBucket: m_actToolBucket->setChecked(true); break;
            case EditorTool::Line: m_actToolLine->setChecked(true); break;
            case EditorTool::Rectangle: m_actToolRect->setChecked(true); break;
            case EditorTool::FilledRectangle: m_actToolFilledRect->setChecked(true); break;
            case EditorTool::Selection: m_actToolSelect->setChecked(true); break;
            case EditorTool::Move: m_actToolMove->setChecked(true); break;
            case EditorTool::Crop: m_actToolCrop->setChecked(true); break;
        }
    });

    // Window
    reg(m_actSaveWorkspace, QStringLiteral("window.save_workspace"), catWin, QStringLiteral("window.save_workspace"), QKeySequence(), &MainWindow::saveWorkspaceLayout);
    reg(m_actResetWorkspace, QStringLiteral("window.reset_workspace"), catWin, QStringLiteral("window.reset_workspace"), QKeySequence(), &MainWindow::resetWorkspaceLayout);

    m_toolsDock->toggleViewAction()->setShortcut(QKeySequence(QStringLiteral("F2")));
    m_framesDock->toggleViewAction()->setShortcut(QKeySequence(QStringLiteral("F3")));
    m_propsDock->toggleViewAction()->setShortcut(QKeySequence(QStringLiteral("F4")));
    m_paletteDock->toggleViewAction()->setShortcut(QKeySequence(QStringLiteral("F5")));
    m_timelineDock->toggleViewAction()->setShortcut(QKeySequence(QStringLiteral("F6")));

    // Help
    m_actAbout = new QAction(this);
    m_actOpenTransDir = new QAction(this);
    m_actExportTransTpl = new QAction(this);
    connect(m_actAbout, &QAction::triggered, this, [this]() {
        AboutDialog dlg(this);
        dlg.exec();
    });
    connect(m_actOpenTransDir, &QAction::triggered, this, []() {
        PlatformIntegration::openDirectoryInFileManager(
            TranslationManager::instance().userTranslationsDirectory());
    });
    connect(m_actExportTransTpl, &QAction::triggered, this, [this]() {
        const QString dest = QFileDialog::getSaveFileName(
            this, trKey(QStringLiteral("pref.export_template")),
            QStringLiteral("template_xx.json"), QStringLiteral("JSON (*.json)"));
        if (dest.isEmpty()) return;
        QString err;
        if (!TranslationManager::instance().exportTemplate(dest, &err)) {
            QMessageBox::warning(this, windowTitle(), err);
        }
    });

    // Build Menu Bar
    auto* mb = menuBar();
    m_fileMenu = mb->addMenu(QString());
    m_fileMenu->addAction(m_actNew);
    m_fileMenu->addAction(m_actOpen);
    m_recentMenu = m_fileMenu->addMenu(QString());
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actSave);
    m_fileMenu->addAction(m_actSaveAs);
    m_fileMenu->addAction(m_actRevert);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actImportImages);
    m_fileMenu->addAction(m_actImportSheet);
    m_fileMenu->addAction(m_actExport);
    m_fileMenu->addAction(m_actExportSheet);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actCloseTab);
    m_fileMenu->addAction(m_actCloseAll);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actPrefs);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actExit);

    m_editMenu = mb->addMenu(QString());
    m_editMenu->addAction(m_actUndo);
    m_editMenu->addAction(m_actRedo);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_actCut);
    m_editMenu->addAction(m_actCopy);
    m_editMenu->addAction(m_actPaste);
    m_editMenu->addAction(m_actClearSel);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_actSelectAll);
    m_editMenu->addAction(m_actDeselect);

    m_viewMenu = mb->addMenu(QString());
    m_viewMenu->addAction(m_actZoomIn);
    m_viewMenu->addAction(m_actZoomOut);
    m_viewMenu->addAction(m_actZoom100);
    m_viewMenu->addAction(m_actZoomFit);
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_actGrid);
    m_viewMenu->addAction(m_actBounds);
    m_viewMenu->addAction(m_actOrigin);
    m_bgMenu = m_viewMenu->addMenu(QString());
    m_bgMenu->addAction(m_actBgChecker);
    m_bgMenu->addAction(m_actBgDark);
    m_bgMenu->addAction(m_actBgLight);
    m_bgMenu->addAction(m_actBgCustom);

    m_spriteMenu = mb->addMenu(QString());
    m_spriteMenu->addAction(m_actRecalcBounds);
    m_convertFmtMenu = m_spriteMenu->addMenu(QString());
    m_convertFmtMenu->addAction(m_actFmtNormal);
    m_convertFmtMenu->addAction(m_actFmtAdditive);
    m_convertFmtMenu->addAction(m_actFmtIndexAlpha);
    m_convertFmtMenu->addAction(m_actFmtAlphaTest);

    m_frameMenu = mb->addMenu(QString());
    m_frameMenu->addAction(m_actAddFrame);
    m_frameMenu->addAction(m_actDupFrame);
    m_frameMenu->addAction(m_actDelFrame);
    m_frameMenu->addSeparator();
    m_frameMenu->addAction(m_actMovePrev);
    m_frameMenu->addAction(m_actMoveNext);
    m_frameMenu->addSeparator();
    m_frameMenu->addAction(m_actImportImages);
    m_frameMenu->addAction(m_actCenterOrigin);

    m_imageMenu = mb->addMenu(QString());
    m_imageMenu->addAction(m_actFlipH);
    m_imageMenu->addAction(m_actFlipV);
    m_imageMenu->addSeparator();
    m_imageMenu->addAction(m_actRotCW);
    m_imageMenu->addAction(m_actRotCCW);
    m_imageMenu->addAction(m_actRot180);
    m_imageMenu->addSeparator();
    m_imageMenu->addAction(m_actCrop);
    m_imageMenu->addAction(m_actResizeCanvas);
    m_imageMenu->addAction(m_actScaleImage);

    m_animMenu = mb->addMenu(QString());
    m_animMenu->addAction(m_actPlayPause);
    m_animMenu->addAction(m_actStop);
    m_animMenu->addSeparator();
    m_animMenu->addAction(m_actPrevFrame);
    m_animMenu->addAction(m_actNextFrame);
    m_animMenu->addAction(m_actFirstFrame);
    m_animMenu->addAction(m_actLastFrame);
    m_animMenu->addSeparator();
    m_animMenu->addAction(m_actLoop);

    m_paletteMenu = mb->addMenu(QString());
    m_paletteMenu->addAction(m_actLoadPal);
    m_paletteMenu->addAction(m_actSavePal);
    m_paletteMenu->addSeparator();
    m_paletteMenu->addAction(m_actGenPalFrame);
    m_paletteMenu->addAction(m_actGenPalAll);
    m_paletteMenu->addSeparator();
    m_paletteMenu->addAction(m_actPickFg);
    m_paletteMenu->addAction(m_actPickBg);
    m_paletteMenu->addAction(m_actSwapColors);
    m_paletteMenu->addAction(m_actResetPal);

    m_toolsMenu = mb->addMenu(QString());
    for (auto* a : {m_actToolPencil, m_actToolEraser, m_actToolPicker, m_actToolBucket, m_actToolLine,
                    m_actToolRect, m_actToolFilledRect, m_actToolSelect, m_actToolMove, m_actToolCrop}) {
        m_toolsMenu->addAction(a);
    }

    m_windowMenu = mb->addMenu(QString());
    m_windowMenu->addAction(m_toolsDock->toggleViewAction());
    m_windowMenu->addAction(m_framesDock->toggleViewAction());
    m_windowMenu->addAction(m_propsDock->toggleViewAction());
    m_windowMenu->addAction(m_paletteDock->toggleViewAction());
    m_windowMenu->addAction(m_timelineDock->toggleViewAction());
    m_windowMenu->addSeparator();
    m_windowMenu->addAction(m_actSaveWorkspace);
    m_windowMenu->addAction(m_actResetWorkspace);

    m_helpMenu = mb->addMenu(QString());
    m_helpMenu->addAction(m_actOpenTransDir);
    m_helpMenu->addAction(m_actExportTransTpl);
    m_helpMenu->addSeparator();
    m_helpMenu->addAction(m_actAbout);

    rebuildRecentFilesMenu();
}

void MainWindow::createToolBar() {
    m_mainToolBar = addToolBar(QStringLiteral("Main Toolbar"));
    m_mainToolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_mainToolBar->setIconSize(QSize(18, 18));

    m_mainToolBar->addAction(m_actNew);
    m_mainToolBar->addAction(m_actOpen);
    m_mainToolBar->addAction(m_actSave);
    m_mainToolBar->addAction(m_actSaveAs);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actImportImages);
    m_mainToolBar->addAction(m_actExport);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actUndo);
    m_mainToolBar->addAction(m_actRedo);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actZoomIn);
    m_mainToolBar->addAction(m_actZoomOut);
    m_mainToolBar->addAction(m_actZoomFit);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actPlayPause);
}

void MainWindow::createStatusBar() {
    m_statusCoord = new QLabel(this);
    m_statusZoom = new QLabel(this);
    m_statusInfo = new QLabel(this);

    m_statusCoord->setMinimumWidth(180);
    m_statusZoom->setMinimumWidth(85);

    statusBar()->addWidget(m_statusInfo, 1);
    statusBar()->addPermanentWidget(m_statusCoord);
    statusBar()->addPermanentWidget(m_statusZoom);
}

SpriteDocument* MainWindow::currentDocument() const {
    const int idx = m_tabBar->currentIndex();
    if (idx >= 0 && idx < static_cast<int>(m_documents.size())) {
        return m_documents[idx];
    }
    return nullptr;
}

int MainWindow::findDocumentByPath(const QString& path) const {
    const QString norm = QFileInfo(path).canonicalFilePath();
    for (int i = 0; i < static_cast<int>(m_documents.size()); ++i) {
        if (!m_documents[i]->filePath().isEmpty() &&
            QFileInfo(m_documents[i]->filePath()).canonicalFilePath() == norm && !norm.isEmpty()) {
            return i;
        }
    }
    return -1;
}

void MainWindow::addDocument(SpriteDocument* doc) {
    m_documents.push_back(doc);
    connect(doc, &SpriteDocument::cleanChanged, this, [this](bool) {
        updateTabTitles();
        updateActionStates();
    });
    connect(doc, &SpriteDocument::filePathChanged, this, [this](const QString&) {
        updateTabTitles();
    });
    connect(doc, &SpriteDocument::metadataChanged, this, [this]() {
        updateStatusBarInfo();
    });
    connect(doc, &SpriteDocument::currentFrameChanged, this, [this](int) {
        updateStatusBarInfo();
        updateActionStates();
    });
    connect(doc, &SpriteDocument::frameListChanged, this, [this]() {
        updateStatusBarInfo();
        updateActionStates();
    });
    connect(doc, &SpriteDocument::selectionChanged, this, [this](const QRect&) {
        updateActionStates();
    });
    connect(doc->undoStack(), &QUndoStack::canUndoChanged, this, &MainWindow::updateActionStates);
    connect(doc->undoStack(), &QUndoStack::canRedoChanged, this, &MainWindow::updateActionStates);

    const int tabIdx = m_tabBar->addTab(doc->displayName());
    m_tabBar->setCurrentIndex(tabIdx);
    onTabChanged(tabIdx);
    updateTabTitles();
}

void MainWindow::onTabChanged(int index) {
    SpriteDocument* doc = (index >= 0 && index < static_cast<int>(m_documents.size()))
        ? m_documents[index]
        : nullptr;

    m_anim->setDocument(doc);
    m_canvas->setDocument(doc);
    m_toolBox->setDocument(doc);
    m_frameList->setDocument(doc);
    m_propsPanel->setDocument(doc);
    m_paletteWidget->setDocument(doc);
    m_timeline->setDocument(doc);

    updateActionStates();
    updateStatusBarInfo();
}

void MainWindow::updateTabTitles() {
    for (int i = 0; i < static_cast<int>(m_documents.size()) && i < m_tabBar->count(); ++i) {
        auto* d = m_documents[i];
        const QString title = d->displayName() + (d->isModified() ? QStringLiteral(" *") : QString());
        m_tabBar->setTabText(i, title);
        m_tabBar->setTabToolTip(i, d->filePath().isEmpty() ? title : d->filePath());
    }
    if (auto* d = currentDocument()) {
        setWindowTitle(QStringLiteral("%1%2 — GoldSrc Sprite Studio")
                           .arg(d->displayName(), d->isModified() ? QStringLiteral(" *") : QString()));
    } else {
        setWindowTitle(QStringLiteral("GoldSrc Sprite Studio"));
    }
}

void MainWindow::updateActionStates() {
    SpriteDocument* d = currentDocument();
    const bool hasDoc = (d != nullptr);

    m_actSave->setEnabled(hasDoc);
    m_actSaveAs->setEnabled(hasDoc);
    m_actRevert->setEnabled(hasDoc && !d->filePath().isEmpty() && d->isModified());
    m_actCloseTab->setEnabled(hasDoc);
    m_actCloseAll->setEnabled(!m_documents.empty());
    m_actExport->setEnabled(hasDoc);
    m_actExportSheet->setEnabled(hasDoc);

    m_actUndo->setEnabled(hasDoc && d->undoStack()->canUndo());
    m_actRedo->setEnabled(hasDoc && d->undoStack()->canRedo());
    m_actCut->setEnabled(hasDoc);
    m_actCopy->setEnabled(hasDoc);
    m_actPaste->setEnabled(hasDoc && m_clipboard.valid);
    m_actClearSel->setEnabled(hasDoc);
    m_actSelectAll->setEnabled(hasDoc);
    m_actDeselect->setEnabled(hasDoc && !d->selectionRect().isNull());

    m_actZoomIn->setEnabled(hasDoc);
    m_actZoomOut->setEnabled(hasDoc);
    m_actZoom100->setEnabled(hasDoc);
    m_actZoomFit->setEnabled(hasDoc);
    m_actRecalcBounds->setEnabled(hasDoc);

    m_actAddFrame->setEnabled(hasDoc);
    m_actDupFrame->setEnabled(hasDoc);
    m_actDelFrame->setEnabled(hasDoc && d->frameCount() > 1);
    m_actMovePrev->setEnabled(hasDoc && d->currentFrameIndex() > 0);
    m_actMoveNext->setEnabled(hasDoc && d->currentFrameIndex() + 1 < d->frameCount());
    m_actCenterOrigin->setEnabled(hasDoc);

    m_actFlipH->setEnabled(hasDoc);
    m_actFlipV->setEnabled(hasDoc);
    m_actRotCW->setEnabled(hasDoc);
    m_actRotCCW->setEnabled(hasDoc);
    m_actRot180->setEnabled(hasDoc);
    m_actCrop->setEnabled(hasDoc && !d->selectionRect().isNull());
    m_actResizeCanvas->setEnabled(hasDoc);
    m_actScaleImage->setEnabled(hasDoc);

    const bool multiFrame = hasDoc && d->frameCount() > 1;
    m_actPlayPause->setEnabled(multiFrame);
    m_actStop->setEnabled(hasDoc);
    m_actPrevFrame->setEnabled(multiFrame);
    m_actNextFrame->setEnabled(multiFrame);
    m_actFirstFrame->setEnabled(multiFrame);
    m_actLastFrame->setEnabled(multiFrame);

    m_actLoadPal->setEnabled(hasDoc);
    m_actSavePal->setEnabled(hasDoc);
    m_actGenPalFrame->setEnabled(hasDoc);
    m_actGenPalAll->setEnabled(hasDoc);
    m_actPickFg->setEnabled(hasDoc);
    m_actPickBg->setEnabled(hasDoc);
    m_actSwapColors->setEnabled(hasDoc);
    m_actResetPal->setEnabled(hasDoc);
}

void MainWindow::updateStatusBarInfo(int x, int y, bool inside, int palIdx) {
    SpriteDocument* d = currentDocument();
    if (!d || !d->currentFrame()) {
        m_statusInfo->clear();
        m_statusCoord->clear();
        m_statusZoom->clear();
        return;
    }

    const auto& s = d->sprite();
    const auto* sub = d->currentFrame();
    m_statusInfo->setText(
        QStringLiteral("%1 | %2 | %3x%4 px | Frame %5/%6")
            .arg(spriteTypeIdentifier(s.type),
                 texFormatIdentifier(s.texFormat))
            .arg(sub->width)
            .arg(sub->height)
            .arg(d->currentFrameIndex() + 1)
            .arg(d->frameCount()));

    if (inside && palIdx >= 0 && palIdx < 256) {
        const QImage ov = d->customOverlayAt(d->currentFrameIndex());
        const bool isCustom = (!ov.isNull() && x >= 0 && y >= 0 && x < ov.width() && y < ov.height() &&
                               ov.pixelColor(x, y).alpha() > 0);
        if (isCustom) {
            const QColor c = d->pixelDisplayColor(d->currentFrameIndex(), x, y);
            m_statusCoord->setText(QStringLiteral("(%1, %2) Custom RGB(%3,%4,%5)")
                                       .arg(x).arg(y).arg(c.red()).arg(c.green()).arg(c.blue()));
        } else {
            const RgbColor c = s.palette[palIdx];
            m_statusCoord->setText(QStringLiteral("(%1, %2) #%3 RGB(%4,%5,%6)")
                                       .arg(x).arg(y).arg(palIdx).arg(c.r).arg(c.g).arg(c.b));
        }
    } else if (x >= 0 && y >= 0) {
        m_statusCoord->setText(QStringLiteral("(%1, %2)").arg(x).arg(y));
    } else {
        m_statusCoord->setText(QStringLiteral("Origin (%1, %2)").arg(sub->originX).arg(sub->originY));
    }

    m_statusZoom->setText(QStringLiteral("%1%").arg(std::lround(m_canvas->zoomFactor() * 100.0)));
}

void MainWindow::newSprite() {
    NewSpriteDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;

    SpriteData data = SpriteData::createEmpty(
        dlg.spriteWidth(), dlg.spriteHeight(), dlg.texFormat(), dlg.spriteType());
    const int count = dlg.initialFrames();
    for (int i = 1; i < count; ++i) {
        SpriteFrameEntry copy = data.frames.front();
        data.frames.push_back(std::move(copy));
    }
    data.recalculateBounds();

    auto* doc = new SpriteDocument(std::move(data), QString(), this);
    doc->setUntitledName(QStringLiteral("Untitled %1.spr").arg(m_untitledCounter++));
    addDocument(doc);
}

void MainWindow::openSpriteDialog() {
    const QStringList files = QFileDialog::getOpenFileNames(
        this, trKey(QStringLiteral("action.open")), QString(),
        QStringLiteral("GoldSrc Sprites (*.spr);;All Files (*)"));
    for (const QString& f : files) {
        openSpriteFile(f);
    }
}

void MainWindow::openSpriteFile(const QString& filePath) {
    if (filePath.isEmpty()) return;
    const int existing = findDocumentByPath(filePath);
    if (existing >= 0) {
        m_tabBar->setCurrentIndex(existing);
        return;
    }

    setCursor(Qt::WaitCursor);
    auto* watcher = new QFutureWatcher<SprReadResult>(this);
    connect(watcher, &QFutureWatcher<SprReadResult>::finished, this, [this, watcher, filePath]() {
        unsetCursor();
        SprReadResult res = watcher->result();
        watcher->deleteLater();

        if (!res.ok) {
            QMessageBox::critical(this, trKey(QStringLiteral("error.open_failed")), res.errorMessage);
            return;
        }
        if (!res.warnings.isEmpty()) {
            statusBar()->showMessage(res.warnings.join(QStringLiteral("; ")), 6000);
        }

        auto* doc = new SpriteDocument(std::move(res.sprite), filePath, this);
        addDocument(doc);
        addRecentFile(filePath);
    });
    watcher->setFuture(QtConcurrent::run([filePath]() {
        return SprReader::readFromFile(filePath);
    }));
}

bool MainWindow::saveCurrentSprite() {
    SpriteDocument* d = currentDocument();
    if (!d) return false;
    if (d->filePath().isEmpty()) {
        return saveCurrentSpriteAs();
    }
    QString err;
    if (!d->saveToFile(d->filePath(), &err)) {
        QMessageBox::critical(this, trKey(QStringLiteral("error.save_failed")), err);
        return false;
    }
    addRecentFile(d->filePath());
    statusBar()->showMessage(trKey(QStringLiteral("status.saved")).arg(d->displayName()), 3000);
    return true;
}

bool MainWindow::saveCurrentSpriteAs() {
    SpriteDocument* d = currentDocument();
    if (!d) return false;

    const QString suggested = d->filePath().isEmpty() ? d->displayName() : d->filePath();
    QString path = QFileDialog::getSaveFileName(
        this, trKey(QStringLiteral("action.save_as")), suggested,
        QStringLiteral("GoldSrc Sprite (*.spr)"));
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".spr"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".spr");
    }

    QString err;
    if (!d->saveToFile(path, &err)) {
        QMessageBox::critical(this, trKey(QStringLiteral("error.save_failed")), err);
        return false;
    }
    addRecentFile(path);
    statusBar()->showMessage(trKey(QStringLiteral("status.saved")).arg(d->displayName()), 3000);
    return true;
}

void MainWindow::revertCurrentSprite() {
    SpriteDocument* d = currentDocument();
    if (!d || d->filePath().isEmpty()) return;

    if (d->isModified()) {
        const auto ans = QMessageBox::question(
            this, trKey(QStringLiteral("action.revert")),
            trKey(QStringLiteral("prompt.revert_confirm")).arg(d->displayName()));
        if (ans != QMessageBox::Yes) return;
    }

    QString err;
    if (!d->reloadFromFile(&err)) {
        QMessageBox::critical(this, trKey(QStringLiteral("error.open_failed")), err);
    }
}

bool MainWindow::confirmSaveIfModified(SpriteDocument* doc) {
    if (!doc || !doc->isModified()) return true;
    QSettings s;
    if (!s.value(keys::kConfirmUnsaved, true).toBool()) return true;

    const auto ans = QMessageBox::question(
        this,
        trKey(QStringLiteral("prompt.unsaved_title")),
        trKey(QStringLiteral("prompt.unsaved_body")).arg(doc->displayName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (ans == QMessageBox::Cancel) return false;
    if (ans == QMessageBox::Save) {
        const int idx = static_cast<int>(std::find(m_documents.begin(), m_documents.end(), doc) - m_documents.begin());
        m_tabBar->setCurrentIndex(idx);
        return saveCurrentSprite();
    }
    return true;
}

bool MainWindow::closeDocumentAt(int index) {
    if (index < 0 || index >= static_cast<int>(m_documents.size())) return true;
    SpriteDocument* doc = m_documents[index];
    if (!confirmSaveIfModified(doc)) return false;

    m_documents.erase(m_documents.begin() + index);
    m_tabBar->removeTab(index);
    doc->deleteLater();
    onTabChanged(m_tabBar->currentIndex());
    updateTabTitles();
    return true;
}

bool MainWindow::closeAllDocuments() {
    while (!m_documents.empty()) {
        if (!closeDocumentAt(static_cast<int>(m_documents.size()) - 1)) {
            return false;
        }
    }
    return true;
}

void MainWindow::importImagesDialog(const QStringList& preselected) {
    SpriteDocument* cur = currentDocument();
    ImportImageDialog dlg(ImportImageDialog::ImportMode::Files,
                          cur ? &cur->sprite() : nullptr,
                          this);
    if (!preselected.isEmpty()) {
        dlg.setInitialFiles(preselected);
    }
    if (dlg.exec() != QDialog::Accepted) return;

    const auto frames = dlg.importedFrames();
    if (frames.empty()) return;

    if (dlg.createNewSprite() || !cur) {
        SpriteData data;
        data.type = dlg.spriteType();
        data.texFormat = dlg.targetTexFormat();
        data.syncType = SpriteSyncType::Sync;
        data.paletteCount = 256;
        data.palette = dlg.importedPalette();
        for (const auto& f : frames) {
            SpriteFrameEntry entry;
            entry.type = SpriteFrameType::Single;
            entry.subFrames.push_back(f);
            data.frames.push_back(std::move(entry));
        }
        data.recalculateBounds();
        auto* doc = new SpriteDocument(std::move(data), QString(), this);
        doc->setUntitledName(QStringLiteral("Imported %1.spr").arg(m_untitledCounter++));
        addDocument(doc);
    } else {
        const auto pal = dlg.importedPalette();
        cur->insertImportedFrames(frames,
                                  dlg.shouldReplacePalette() ? &pal : nullptr,
                                  dlg.shouldReplacePalette(),
                                  cur->currentFrameIndex() + 1,
                                  QStringLiteral("Import Frame(s)"));
    }
}

void MainWindow::importSpriteSheetDialog(const QString& preselected) {
    SpriteDocument* cur = currentDocument();
    ImportImageDialog dlg(ImportImageDialog::ImportMode::SpriteSheet,
                          cur ? &cur->sprite() : nullptr,
                          this);
    if (!preselected.isEmpty()) {
        dlg.setInitialFiles({preselected});
    }
    if (dlg.exec() != QDialog::Accepted) return;

    const auto frames = dlg.importedFrames();
    if (frames.empty()) return;

    if (dlg.createNewSprite() || !cur) {
        SpriteData data;
        data.type = dlg.spriteType();
        data.texFormat = dlg.targetTexFormat();
        data.syncType = SpriteSyncType::Sync;
        data.paletteCount = 256;
        data.palette = dlg.importedPalette();
        for (const auto& f : frames) {
            SpriteFrameEntry entry;
            entry.type = SpriteFrameType::Single;
            entry.subFrames.push_back(f);
            data.frames.push_back(std::move(entry));
        }
        data.recalculateBounds();
        auto* doc = new SpriteDocument(std::move(data), QString(), this);
        doc->setUntitledName(QStringLiteral("Sheet %1.spr").arg(m_untitledCounter++));
        addDocument(doc);
    } else {
        const auto pal = dlg.importedPalette();
        cur->insertImportedFrames(frames,
                                  dlg.shouldReplacePalette() ? &pal : nullptr,
                                  dlg.shouldReplacePalette(),
                                  cur->currentFrameIndex() + 1,
                                  QStringLiteral("Import Sprite Sheet"));
    }
}

void MainWindow::exportDialog(bool spriteSheetMode) {
    SpriteDocument* d = currentDocument();
    if (!d) return;

    ExportDialog dlg(d->sprite(), d->currentFrameIndex(), d->selectedFrames(), spriteSheetMode, this);
    if (dlg.exec() != QDialog::Accepted) return;

    const SpriteData spriteCopy = d->sprite();
    const auto scope = dlg.exportScope();
    const ImageFormat fmt = dlg.imageFormat();
    const QString dest = dlg.destinationPath();
    const QString prefix = dlg.filePrefix();
    const int cols = dlg.sheetColumns();
    const int pad = dlg.sheetPadding();
    const bool writeSidecar = dlg.exportMetadataSidecar();
    const std::vector<int> indices = dlg.resolvedFrameIndices();

    std::vector<QImage> renderedFrames;
    renderedFrames.reserve(indices.size());
    for (int idx : indices) {
        renderedFrames.push_back(d->renderFrameRgba(idx, true));
    }

    setCursor(Qt::WaitCursor);
    auto* watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher]() {
        unsetCursor();
        const QString err = watcher->result();
        watcher->deleteLater();
        if (!err.isEmpty()) {
            QMessageBox::critical(this, trKey(QStringLiteral("dialog.export.title")), err);
        } else {
            statusBar()->showMessage(trKey(QStringLiteral("status.exported")), 4000);
        }
    });

    watcher->setFuture(QtConcurrent::run([=]() -> QString {
        QString err;
        if (scope == ExportDialog::Scope::CurrentFrame) {
            if (renderedFrames.empty() || renderedFrames.front().isNull()) return QStringLiteral("No frame selected.");
            if (!ImageIO::saveImage(dest, renderedFrames.front(), fmt, &err)) return err;
            if (writeSidecar) {
                ImageIO::writeMetadataSidecar(dest + QStringLiteral(".sprite.json"), spriteCopy, indices, &err);
            }
        } else if (scope == ExportDialog::Scope::SpriteSheet) {
            int maxW = 1, maxH = 1;
            for (const QImage& img : renderedFrames) {
                if (!img.isNull()) {
                    maxW = std::max(maxW, img.width());
                    maxH = std::max(maxH, img.height());
                }
            }
            const int useCols = std::max(1, cols);
            const int rows = (static_cast<int>(renderedFrames.size()) + useCols - 1) / useCols;
            const int cellW = maxW + pad;
            const int cellH = maxH + pad;
            QImage sheet(useCols * cellW - pad, std::max(1, rows * cellH - pad), QImage::Format_RGBA8888);
            sheet.fill(Qt::transparent);
            QPainter sp(&sheet);
            for (size_t i = 0; i < renderedFrames.size(); ++i) {
                if (renderedFrames[i].isNull()) continue;
                const int col = static_cast<int>(i) % useCols;
                const int row = static_cast<int>(i) / useCols;
                sp.drawImage(col * cellW, row * cellH, renderedFrames[i]);
            }
            sp.end();
            if (!ImageIO::saveImage(dest, sheet, fmt, &err)) return err;
            if (writeSidecar) {
                ImageIO::writeMetadataSidecar(dest + QStringLiteral(".sprite.json"), spriteCopy, indices, &err);
            }
        } else {
            QDir dir(dest);
            if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
                return QStringLiteral("Failed to create export directory '%1'.").arg(dest);
            }
            const QString ext = ImageIO::formatExtension(fmt);
            for (size_t i = 0; i < indices.size() && i < renderedFrames.size(); ++i) {
                if (renderedFrames[i].isNull()) continue;
                const QString fileName = QStringLiteral("%1%2.%3")
                    .arg(prefix)
                    .arg(indices[i], 3, 10, QLatin1Char('0'))
                    .arg(ext);
                if (!ImageIO::saveImage(dir.filePath(fileName), renderedFrames[i], fmt, &err)) return err;
            }
            if (writeSidecar) {
                ImageIO::writeMetadataSidecar(
                    dir.filePath(prefix + QStringLiteral("metadata.sprite.json")),
                    spriteCopy, indices, &err);
            }
        }
        return QString();
    }));
}

void MainWindow::openPreferences() {
    PreferencesDialog dlg(m_shortcuts, this);
    connect(&dlg, &PreferencesDialog::canvasSettingsChanged, this, &MainWindow::applyStoredSettings);
    connect(&dlg, &PreferencesDialog::editorSettingsChanged, this, &MainWindow::applyStoredSettings);
    connect(&dlg, &PreferencesDialog::animationSettingsChanged, this, &MainWindow::applyStoredSettings);
    dlg.exec();
}

void MainWindow::applyStoredSettings() {
    QSettings s;
    const auto bgMode = static_cast<CanvasBackgroundMode>(s.value(keys::kCanvasBgMode, 0).toInt());
    m_canvas->setBackgroundMode(bgMode);
    m_actBgChecker->setChecked(bgMode == CanvasBackgroundMode::Checkerboard);
    m_actBgDark->setChecked(bgMode == CanvasBackgroundMode::Dark);
    m_actBgLight->setChecked(bgMode == CanvasBackgroundMode::Light);
    m_actBgCustom->setChecked(bgMode == CanvasBackgroundMode::Custom);

    const QColor customBg(s.value(keys::kCanvasCustomBg, QStringLiteral("#2A2E36")).toString());
    if (customBg.isValid()) m_canvas->setCustomBackgroundColor(customBg);
    m_canvas->setCheckerboardSize(s.value(keys::kCanvasCheckerSize, 8).toInt());

    const bool grid = s.value(keys::kCanvasShowGrid, true).toBool();
    const bool bounds = s.value(keys::kCanvasShowBounds, true).toBool();
    const bool origin = s.value(keys::kCanvasShowOrigin, true).toBool();
    m_canvas->setShowPixelGrid(grid);
    m_canvas->setShowImageBounds(bounds);
    m_canvas->setShowOriginCrosshair(origin);
    m_actGrid->setChecked(grid);
    m_actBounds->setChecked(bounds);
    m_actOrigin->setChecked(origin);

    const int brush = s.value(keys::kEditorDefaultBrush, 1).toInt();
    m_canvas->setBrushSize(brush);
    m_toolBox->setBrushSize(brush);

    m_anim->setFps(s.value(keys::kAnimDefaultFps, 10.0).toDouble());
    m_anim->setLooping(s.value(keys::kAnimDefaultLoop, true).toBool());
    m_anim->setUseFrameIntervals(s.value(keys::kAnimUseIntervals, false).toBool());
}

void MainWindow::saveWorkspaceLayout() {
    QSettings s;
    s.setValue(keys::kWindowGeometry, saveGeometry());
    s.setValue(keys::kWindowState, saveState());
    statusBar()->showMessage(trKey(QStringLiteral("status.workspace_saved")), 3000);
}

void MainWindow::resetWorkspaceLayout() {
    restoreState(m_defaultWorkspaceState);
    for (auto* dock : {m_toolsDock, m_framesDock, m_propsDock, m_paletteDock, m_timelineDock}) {
        dock->setVisible(true);
    }
    statusBar()->showMessage(trKey(QStringLiteral("status.workspace_reset")), 3000);
}

void MainWindow::addRecentFile(const QString& path) {
    QSettings s;
    const int maxRecent = std::max(0, s.value(keys::kMaxRecentFiles, 10).toInt());
    QStringList recent = s.value(keys::kRecentFiles).toStringList();
    recent.removeAll(path);
    if (maxRecent > 0) {
        recent.prepend(path);
        while (recent.size() > maxRecent) recent.removeLast();
    }
    s.setValue(keys::kRecentFiles, recent);
    rebuildRecentFilesMenu();
}

void MainWindow::rebuildRecentFilesMenu() {
    m_recentMenu->clear();
    QSettings s;
    const QStringList recent = s.value(keys::kRecentFiles).toStringList();
    if (recent.isEmpty()) {
        QAction* empty = m_recentMenu->addAction(trKey(QStringLiteral("file.no_recent")));
        empty->setEnabled(false);
        return;
    }
    for (const QString& path : recent) {
        QAction* act = m_recentMenu->addAction(QFileInfo(path).fileName() + QStringLiteral("  (") + path + QStringLiteral(")"));
        connect(act, &QAction::triggered, this, [this, path]() { openSpriteFile(path); });
    }
    m_recentMenu->addSeparator();
    QAction* clearAct = m_recentMenu->addAction(trKey(QStringLiteral("file.clear_recent")));
    connect(clearAct, &QAction::triggered, this, [this]() {
        QSettings st;
        st.remove(keys::kRecentFiles);
        rebuildRecentFilesMenu();
    });
}

void MainWindow::openFilesFromArgs(const QStringList& paths) {
    QStringList imageFiles;
    for (const QString& p : paths) {
        const QString ext = QFileInfo(p).suffix().toLower();
        if (ext == QStringLiteral("spr")) {
            openSpriteFile(p);
        } else if (ext == QStringLiteral("png") || ext == QStringLiteral("bmp") || ext == QStringLiteral("tga")) {
            imageFiles.append(p);
        }
    }
    if (!imageFiles.isEmpty()) {
        importImagesDialog(imageFiles);
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    QStringList paths;
    for (const QUrl& url : event->mimeData()->urls()) {
        if (url.isLocalFile()) paths.append(url.toLocalFile());
    }
    openFilesFromArgs(paths);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!closeAllDocuments()) {
        event->ignore();
        return;
    }
    saveWorkspaceLayout();
    event->accept();
}

void MainWindow::refreshIcons() {
    m_actNew->setIcon(IconHelper::icon(QStringLiteral("new"), this));
    m_actOpen->setIcon(IconHelper::icon(QStringLiteral("open"), this));
    m_actSave->setIcon(IconHelper::icon(QStringLiteral("save"), this));
    m_actSaveAs->setIcon(IconHelper::icon(QStringLiteral("save_as"), this));
    m_actImportImages->setIcon(IconHelper::icon(QStringLiteral("import"), this));
    m_actExport->setIcon(IconHelper::icon(QStringLiteral("export"), this));
    m_actUndo->setIcon(IconHelper::icon(QStringLiteral("undo"), this));
    m_actRedo->setIcon(IconHelper::icon(QStringLiteral("redo"), this));
    m_actZoomIn->setIcon(IconHelper::icon(QStringLiteral("zoom_in"), this));
    m_actZoomOut->setIcon(IconHelper::icon(QStringLiteral("zoom_out"), this));
    m_actZoomFit->setIcon(IconHelper::icon(QStringLiteral("zoom_fit"), this));
    m_actPlayPause->setIcon(IconHelper::icon(
        m_anim->isPlaying() ? QStringLiteral("pause") : QStringLiteral("play"), this));
    m_actGrid->setIcon(IconHelper::icon(QStringLiteral("grid"), this));
    m_actOrigin->setIcon(IconHelper::icon(QStringLiteral("origin"), this));

    m_toolBox->retranslateUi();
    m_frameList->retranslateUi();
    m_timeline->retranslateUi();
}

void MainWindow::retranslateUi() {
    m_fileMenu->setTitle(trKey(QStringLiteral("menu.file")));
    m_recentMenu->setTitle(trKey(QStringLiteral("file.recent")));
    m_editMenu->setTitle(trKey(QStringLiteral("menu.edit")));
    m_viewMenu->setTitle(trKey(QStringLiteral("menu.view")));
    m_bgMenu->setTitle(trKey(QStringLiteral("view.canvas_bg")));
    m_spriteMenu->setTitle(trKey(QStringLiteral("menu.sprite")));
    m_convertFmtMenu->setTitle(trKey(QStringLiteral("sprite.convert_format")));
    m_frameMenu->setTitle(trKey(QStringLiteral("menu.frame")));
    m_imageMenu->setTitle(trKey(QStringLiteral("menu.image")));
    m_animMenu->setTitle(trKey(QStringLiteral("menu.animation")));
    m_paletteMenu->setTitle(trKey(QStringLiteral("menu.palette")));
    m_toolsMenu->setTitle(trKey(QStringLiteral("menu.tools")));
    m_windowMenu->setTitle(trKey(QStringLiteral("menu.window")));
    m_helpMenu->setTitle(trKey(QStringLiteral("menu.help")));

    m_shortcuts->retranslateActions();

    m_actBgChecker->setText(trKey(QStringLiteral("view.bg_checker")));
    m_actBgDark->setText(trKey(QStringLiteral("view.bg_dark")));
    m_actBgLight->setText(trKey(QStringLiteral("view.bg_light")));
    m_actBgCustom->setText(trKey(QStringLiteral("view.bg_custom")));

    m_actFmtNormal->setText(QStringLiteral("SPR_NORMAL (0)"));
    m_actFmtAdditive->setText(QStringLiteral("SPR_ADDITIVE (1)"));
    m_actFmtIndexAlpha->setText(QStringLiteral("SPR_INDEXALPHA (2)"));
    m_actFmtAlphaTest->setText(QStringLiteral("SPR_ALPHTEST (3)"));

    m_actAbout->setText(trKey(QStringLiteral("help.about")));
    m_actOpenTransDir->setText(trKey(QStringLiteral("pref.open_translations_dir")));
    m_actExportTransTpl->setText(trKey(QStringLiteral("pref.export_template")));

    m_toolsDock->setWindowTitle(trKey(QStringLiteral("dock.tools")));
    m_framesDock->setWindowTitle(trKey(QStringLiteral("dock.frames")));
    m_propsDock->setWindowTitle(trKey(QStringLiteral("dock.properties")));
    m_paletteDock->setWindowTitle(trKey(QStringLiteral("dock.palette")));
    m_timelineDock->setWindowTitle(trKey(QStringLiteral("dock.timeline")));

    m_toolBox->retranslateUi();
    m_frameList->retranslateUi();
    m_propsPanel->retranslateUi();
    m_paletteWidget->retranslateUi();
    m_timeline->retranslateUi();
    rebuildRecentFilesMenu();
    updateTabTitles();
}

} // namespace gss
