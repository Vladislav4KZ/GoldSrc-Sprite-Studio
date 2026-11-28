#pragma once

#include "../../core/animation/AnimationController.h"
#include "../../core/document/SpriteDocument.h"
#include "../../editor/canvas/SpriteCanvasWidget.h"
#include "../../editor/timeline/TimelineWidget.h"
#include "../commands/ShortcutManager.h"
#include "../panels/FrameListWidget.h"
#include "../panels/PropertiesPanelWidget.h"
#include "../panels/ToolBoxWidget.h"
#include "../widgets/PaletteWidget.h"

#include <QAction>
#include <QByteArray>
#include <QDockWidget>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QTabBar>
#include <QToolBar>
#include <vector>

namespace gss {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void openFilesFromArgs(const QStringList& paths);

public slots:
    void newSprite();
    void openSpriteDialog();
    void openSpriteFile(const QString& filePath);
    bool saveCurrentSprite();
    bool saveCurrentSpriteAs();
    void revertCurrentSprite();
    bool closeDocumentAt(int index);
    bool closeAllDocuments();

    void importImagesDialog(const QStringList& preselected = {});
    void importSpriteSheetDialog(const QString& preselected = {});
    void exportDialog(bool spriteSheetMode = false);

    void openPreferences();
    void resetWorkspaceLayout();
    void saveWorkspaceLayout();

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private slots:
    void onTabChanged(int index);
    void retranslateUi();
    void refreshIcons();
    void updateActionStates();
    void updateTabTitles();
    void updateStatusBarInfo(int x = -1, int y = -1, bool inside = false, int palIdx = -1);

private:
    void createActionsAndMenus();
    void createToolBar();
    void createDocks();
    void createStatusBar();
    void addDocument(SpriteDocument* doc);
    SpriteDocument* currentDocument() const;
    int findDocumentByPath(const QString& path) const;
    void addRecentFile(const QString& path);
    void rebuildRecentFilesMenu();
    void applyStoredSettings();
    bool confirmSaveIfModified(SpriteDocument* doc);

    // Core subsystems
    AnimationController* m_anim = nullptr;
    ShortcutManager* m_shortcuts = nullptr;
    std::vector<SpriteDocument*> m_documents;
    SpriteDocument::IndexedClipboardData m_clipboard;
    int m_untitledCounter = 1;
    QByteArray m_defaultWorkspaceState;

    // Central widgets
    QTabBar* m_tabBar = nullptr;
    SpriteCanvasWidget* m_canvas = nullptr;

    // Docks & panel widgets
    QDockWidget* m_toolsDock = nullptr;
    QDockWidget* m_framesDock = nullptr;
    QDockWidget* m_propsDock = nullptr;
    QDockWidget* m_paletteDock = nullptr;
    QDockWidget* m_timelineDock = nullptr;

    ToolBoxWidget* m_toolBox = nullptr;
    FrameListWidget* m_frameList = nullptr;
    PropertiesPanelWidget* m_propsPanel = nullptr;
    PaletteWidget* m_paletteWidget = nullptr;
    TimelineWidget* m_timeline = nullptr;

    QToolBar* m_mainToolBar = nullptr;

    // Status bar widgets
    QLabel* m_statusCoord = nullptr;
    QLabel* m_statusZoom = nullptr;
    QLabel* m_statusInfo = nullptr;

    // Menus
    QMenu* m_fileMenu = nullptr;
    QMenu* m_recentMenu = nullptr;
    QMenu* m_editMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_bgMenu = nullptr;
    QMenu* m_spriteMenu = nullptr;
    QMenu* m_convertFmtMenu = nullptr;
    QMenu* m_frameMenu = nullptr;
    QMenu* m_imageMenu = nullptr;
    QMenu* m_animMenu = nullptr;
    QMenu* m_paletteMenu = nullptr;
    QMenu* m_toolsMenu = nullptr;
    QMenu* m_windowMenu = nullptr;
    QMenu* m_helpMenu = nullptr;

    // Actions
    QAction* m_actNew = nullptr;
    QAction* m_actOpen = nullptr;
    QAction* m_actSave = nullptr;
    QAction* m_actSaveAs = nullptr;
    QAction* m_actRevert = nullptr;
    QAction* m_actCloseTab = nullptr;
    QAction* m_actCloseAll = nullptr;
    QAction* m_actImportImages = nullptr;
    QAction* m_actImportSheet = nullptr;
    QAction* m_actExport = nullptr;
    QAction* m_actExportSheet = nullptr;
    QAction* m_actPrefs = nullptr;
    QAction* m_actExit = nullptr;

    QAction* m_actUndo = nullptr;
    QAction* m_actRedo = nullptr;
    QAction* m_actCut = nullptr;
    QAction* m_actCopy = nullptr;
    QAction* m_actPaste = nullptr;
    QAction* m_actClearSel = nullptr;
    QAction* m_actSelectAll = nullptr;
    QAction* m_actDeselect = nullptr;

    QAction* m_actZoomIn = nullptr;
    QAction* m_actZoomOut = nullptr;
    QAction* m_actZoom100 = nullptr;
    QAction* m_actZoomFit = nullptr;
    QAction* m_actGrid = nullptr;
    QAction* m_actBounds = nullptr;
    QAction* m_actOrigin = nullptr;
    QAction* m_actBgChecker = nullptr;
    QAction* m_actBgDark = nullptr;
    QAction* m_actBgLight = nullptr;
    QAction* m_actBgCustom = nullptr;

    QAction* m_actRecalcBounds = nullptr;
    QAction* m_actFmtNormal = nullptr;
    QAction* m_actFmtAdditive = nullptr;
    QAction* m_actFmtIndexAlpha = nullptr;
    QAction* m_actFmtAlphaTest = nullptr;

    QAction* m_actAddFrame = nullptr;
    QAction* m_actDupFrame = nullptr;
    QAction* m_actDelFrame = nullptr;
    QAction* m_actMovePrev = nullptr;
    QAction* m_actMoveNext = nullptr;
    QAction* m_actCenterOrigin = nullptr;

    QAction* m_actFlipH = nullptr;
    QAction* m_actFlipV = nullptr;
    QAction* m_actRotCW = nullptr;
    QAction* m_actRotCCW = nullptr;
    QAction* m_actRot180 = nullptr;
    QAction* m_actCrop = nullptr;
    QAction* m_actResizeCanvas = nullptr;
    QAction* m_actScaleImage = nullptr;

    QAction* m_actPlayPause = nullptr;
    QAction* m_actStop = nullptr;
    QAction* m_actPrevFrame = nullptr;
    QAction* m_actNextFrame = nullptr;
    QAction* m_actFirstFrame = nullptr;
    QAction* m_actLastFrame = nullptr;
    QAction* m_actLoop = nullptr;

    QAction* m_actLoadPal = nullptr;
    QAction* m_actSavePal = nullptr;
    QAction* m_actGenPalFrame = nullptr;
    QAction* m_actGenPalAll = nullptr;
    QAction* m_actPickFg = nullptr;
    QAction* m_actPickBg = nullptr;
    QAction* m_actSwapColors = nullptr;
    QAction* m_actResetPal = nullptr;

    QAction* m_actToolPencil = nullptr;
    QAction* m_actToolEraser = nullptr;
    QAction* m_actToolPicker = nullptr;
    QAction* m_actToolBucket = nullptr;
    QAction* m_actToolLine = nullptr;
    QAction* m_actToolRect = nullptr;
    QAction* m_actToolFilledRect = nullptr;
    QAction* m_actToolSelect = nullptr;
    QAction* m_actToolMove = nullptr;
    QAction* m_actToolCrop = nullptr;

    QAction* m_actSaveWorkspace = nullptr;
    QAction* m_actResetWorkspace = nullptr;

    QAction* m_actAbout = nullptr;
    QAction* m_actOpenTransDir = nullptr;
    QAction* m_actExportTransTpl = nullptr;
};

} // namespace gss
