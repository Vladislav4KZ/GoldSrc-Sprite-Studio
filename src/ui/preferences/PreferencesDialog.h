#pragma once

#include "../../editor/tools/ToolTypes.h"
#include "../../themes/ThemeManager.h"
#include "../commands/ShortcutManager.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>

namespace gss {

class PreferencesDialog : public QDialog {
    Q_OBJECT
public:
    PreferencesDialog(ShortcutManager* shortcuts, QWidget* parent = nullptr);

signals:
    void canvasSettingsChanged();
    void editorSettingsChanged();
    void animationSettingsChanged();

private slots:
    void applyChanges();
    void reloadLanguagesList();
    void populateShortcutsTable();
    void filterShortcuts(const QString& text);
    void resetAllShortcuts();

private:
    QWidget* buildGeneralPage();
    QWidget* buildAppearancePage();
    QWidget* buildLanguagePage();
    QWidget* buildEditorPage();
    QWidget* buildCanvasPage();
    QWidget* buildAnimationPage();
    QWidget* buildShortcutsPage();
    QWidget* buildFileAssocPage();

    ShortcutManager* m_shortcuts = nullptr;
    QListWidget* m_sectionList = nullptr;
    QStackedWidget* m_stack = nullptr;

    // General
    QSpinBox* m_maxRecentSpin = nullptr;
    QCheckBox* m_confirmUnsavedCheck = nullptr;

    // Appearance
    QComboBox* m_themeCombo = nullptr;

    // Language
    QComboBox* m_langCombo = nullptr;
    QLabel* m_langDirLabel = nullptr;
    QLabel* m_langWarnLabel = nullptr;

    // Editor
    QSpinBox* m_defaultBrushSpin = nullptr;

    // Canvas
    QComboBox* m_bgModeCombo = nullptr;
    QPushButton* m_customBgBtn = nullptr;
    QColor m_customBgColor = QColor(42, 46, 54);
    QSpinBox* m_checkerSpin = nullptr;
    QCheckBox* m_gridCheck = nullptr;
    QCheckBox* m_boundsCheck = nullptr;
    QCheckBox* m_originCheck = nullptr;

    // Animation
    QDoubleSpinBox* m_fpsSpin = nullptr;
    QCheckBox* m_loopCheck = nullptr;
    QCheckBox* m_intervalsCheck = nullptr;

    // Shortcuts
    QLineEdit* m_shortcutFilter = nullptr;
    QTableWidget* m_shortcutTable = nullptr;
    QLabel* m_shortcutWarnLabel = nullptr;
};

} // namespace gss
