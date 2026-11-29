#include "PreferencesDialog.h"
#include "../../app/SettingsKeys.h"
#include "../../localization/TranslationManager.h"
#include "../../platform/PlatformIntegration.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QSettings>
#include <QVBoxLayout>

namespace gss {

PreferencesDialog::PreferencesDialog(ShortcutManager* shortcuts, QWidget* parent)
    : QDialog(parent),
      m_shortcuts(shortcuts) {
    setWindowTitle(trKey(QStringLiteral("dialog.preferences.title")));
    setMinimumSize(760, 500);

    auto* root = new QVBoxLayout(this);
    auto* body = new QHBoxLayout();
    body->setSpacing(10);

    m_sectionList = new QListWidget(this);
    m_sectionList->setFixedWidth(180);
    m_sectionList->addItems({
        trKey(QStringLiteral("pref.section.general")),
        trKey(QStringLiteral("pref.section.appearance")),
        trKey(QStringLiteral("pref.section.language")),
        trKey(QStringLiteral("pref.section.editor")),
        trKey(QStringLiteral("pref.section.canvas")),
        trKey(QStringLiteral("pref.section.animation")),
        trKey(QStringLiteral("pref.section.shortcuts")),
        trKey(QStringLiteral("pref.section.file_assoc"))
    });

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(buildGeneralPage());
    m_stack->addWidget(buildAppearancePage());
    m_stack->addWidget(buildLanguagePage());
    m_stack->addWidget(buildEditorPage());
    m_stack->addWidget(buildCanvasPage());
    m_stack->addWidget(buildAnimationPage());
    m_stack->addWidget(buildShortcutsPage());
    m_stack->addWidget(buildFileAssocPage());

    body->addWidget(m_sectionList);
    body->addWidget(m_stack, 1);
    root->addLayout(body, 1);

    connect(m_sectionList, &QListWidget::currentRowChanged, m_stack, &QStackedWidget::setCurrentIndex);
    m_sectionList->setCurrentRow(0);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        applyChanges();
        accept();
    });
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &PreferencesDialog::applyChanges);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

QWidget* PreferencesDialog::buildGeneralPage() {
    auto* page = new QWidget(this);
    auto* form = new QFormLayout(page);
    QSettings s;

    m_maxRecentSpin = new QSpinBox(page);
    m_maxRecentSpin->setRange(0, 30);
    m_maxRecentSpin->setValue(s.value(keys::kMaxRecentFiles, 10).toInt());

    m_confirmUnsavedCheck = new QCheckBox(trKey(QStringLiteral("pref.confirm_unsaved")), page);
    m_confirmUnsavedCheck->setChecked(s.value(keys::kConfirmUnsaved, true).toBool());

    form->addRow(trKey(QStringLiteral("pref.max_recent")), m_maxRecentSpin);
    form->addRow(QString(), m_confirmUnsavedCheck);
    return page;
}

QWidget* PreferencesDialog::buildAppearancePage() {
    auto* page = new QWidget(this);
    auto* form = new QFormLayout(page);

    m_themeCombo = new QComboBox(page);
    m_themeCombo->addItem(trKey(QStringLiteral("theme.system")), static_cast<int>(ThemeMode::System));
    m_themeCombo->addItem(trKey(QStringLiteral("theme.light")), static_cast<int>(ThemeMode::Light));
    m_themeCombo->addItem(trKey(QStringLiteral("theme.dark")), static_cast<int>(ThemeMode::Dark));

    const int curIdx = m_themeCombo->findData(static_cast<int>(ThemeManager::instance().themeMode()));
    if (curIdx >= 0) m_themeCombo->setCurrentIndex(curIdx);

    form->addRow(trKey(QStringLiteral("pref.theme")), m_themeCombo);
    return page;
}

QWidget* PreferencesDialog::buildLanguagePage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    auto* form = new QFormLayout();

    m_langCombo = new QComboBox(page);
    form->addRow(trKey(QStringLiteral("pref.language")), m_langCombo);
    layout->addLayout(form);

    m_langDirLabel = new QLabel(page);
    m_langDirLabel->setWordWrap(true);
    m_langDirLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_langDirLabel->setText(
        QStringLiteral("%1: %2")
            .arg(trKey(QStringLiteral("pref.translations_dir")),
                 TranslationManager::instance().userTranslationsDirectory()));
    layout->addWidget(m_langDirLabel);

    auto* btnRow = new QHBoxLayout();
    auto* openDirBtn = new QPushButton(trKey(QStringLiteral("pref.open_translations_dir")), page);
    auto* reloadBtn = new QPushButton(trKey(QStringLiteral("pref.reload_translations")), page);
    auto* exportTplBtn = new QPushButton(trKey(QStringLiteral("pref.export_template")), page);
    btnRow->addWidget(openDirBtn);
    btnRow->addWidget(reloadBtn);
    btnRow->addWidget(exportTplBtn);
    btnRow->addStretch();
    layout->addLayout(btnRow);

    m_langWarnLabel = new QLabel(page);
    m_langWarnLabel->setWordWrap(true);
    layout->addWidget(m_langWarnLabel);
    layout->addStretch();

    connect(openDirBtn, &QPushButton::clicked, this, []() {
        PlatformIntegration::openDirectoryInFileManager(
            TranslationManager::instance().userTranslationsDirectory());
    });
    connect(reloadBtn, &QPushButton::clicked, this, [this]() {
        TranslationManager::instance().discoverLanguages();
        reloadLanguagesList();
    });
    connect(exportTplBtn, &QPushButton::clicked, this, [this]() {
        const QString dest = QFileDialog::getSaveFileName(
            this, trKey(QStringLiteral("pref.export_template")),
            QStringLiteral("template_xx.json"), QStringLiteral("JSON (*.json)"));
        if (dest.isEmpty()) return;
        QString err;
        if (!TranslationManager::instance().exportTemplate(dest, &err)) {
            QMessageBox::warning(this, windowTitle(), err);
        } else {
            QMessageBox::information(this, windowTitle(), trKey(QStringLiteral("pref.template_exported")));
        }
    });

    reloadLanguagesList();
    return page;
}

void PreferencesDialog::reloadLanguagesList() {
    m_langCombo->clear();
    const auto& packs = TranslationManager::instance().availablePacks();
    for (const auto& p : packs) {
        m_langCombo->addItem(QStringLiteral("%1 (%2)").arg(p.displayName, p.languageId), p.languageId);
    }
    const int idx = m_langCombo->findData(TranslationManager::instance().currentLanguage());
    if (idx >= 0) m_langCombo->setCurrentIndex(idx);

    const QStringList& warns = TranslationManager::instance().loadWarnings();
    if (warns.isEmpty()) {
        m_langWarnLabel->clear();
    } else {
        m_langWarnLabel->setText(warns.join(QStringLiteral("\n")));
    }
}

QWidget* PreferencesDialog::buildEditorPage() {
    auto* page = new QWidget(this);
    auto* form = new QFormLayout(page);
    QSettings s;

    m_defaultBrushSpin = new QSpinBox(page);
    m_defaultBrushSpin->setRange(1, 32);
    m_defaultBrushSpin->setValue(s.value(keys::kEditorDefaultBrush, 1).toInt());

    form->addRow(trKey(QStringLiteral("pref.default_brush")), m_defaultBrushSpin);
    return page;
}

QWidget* PreferencesDialog::buildCanvasPage() {
    auto* page = new QWidget(this);
    auto* form = new QFormLayout(page);
    QSettings s;

    m_bgModeCombo = new QComboBox(page);
    m_bgModeCombo->addItem(trKey(QStringLiteral("view.bg_checker")), static_cast<int>(CanvasBackgroundMode::Checkerboard));
    m_bgModeCombo->addItem(trKey(QStringLiteral("view.bg_dark")), static_cast<int>(CanvasBackgroundMode::Dark));
    m_bgModeCombo->addItem(trKey(QStringLiteral("view.bg_light")), static_cast<int>(CanvasBackgroundMode::Light));
    m_bgModeCombo->addItem(trKey(QStringLiteral("view.bg_custom")), static_cast<int>(CanvasBackgroundMode::Custom));
    const int bgIdx = m_bgModeCombo->findData(s.value(keys::kCanvasBgMode, 0).toInt());
    if (bgIdx >= 0) m_bgModeCombo->setCurrentIndex(bgIdx);

    m_customBgColor = QColor(s.value(keys::kCanvasCustomBg, QStringLiteral("#2A2E36")).toString());
    if (!m_customBgColor.isValid()) m_customBgColor = QColor(42, 46, 54);
    m_customBgBtn = new QPushButton(m_customBgColor.name().toUpper(), page);
    connect(m_customBgBtn, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(m_customBgColor, this);
        if (c.isValid()) {
            m_customBgColor = c;
            m_customBgBtn->setText(c.name().toUpper());
        }
    });

    m_checkerSpin = new QSpinBox(page);
    m_checkerSpin->setRange(4, 32);
    m_checkerSpin->setValue(s.value(keys::kCanvasCheckerSize, 8).toInt());

    m_gridCheck = new QCheckBox(trKey(QStringLiteral("view.pixel_grid")), page);
    m_gridCheck->setChecked(s.value(keys::kCanvasShowGrid, true).toBool());

    m_boundsCheck = new QCheckBox(trKey(QStringLiteral("view.image_bounds")), page);
    m_boundsCheck->setChecked(s.value(keys::kCanvasShowBounds, true).toBool());

    m_originCheck = new QCheckBox(trKey(QStringLiteral("view.origin_crosshair")), page);
    m_originCheck->setChecked(s.value(keys::kCanvasShowOrigin, true).toBool());

    form->addRow(trKey(QStringLiteral("view.canvas_bg")), m_bgModeCombo);
    form->addRow(trKey(QStringLiteral("pref.custom_bg_color")), m_customBgBtn);
    form->addRow(trKey(QStringLiteral("pref.checker_size")), m_checkerSpin);
    form->addRow(QString(), m_gridCheck);
    form->addRow(QString(), m_boundsCheck);
    form->addRow(QString(), m_originCheck);
    return page;
}

QWidget* PreferencesDialog::buildAnimationPage() {
    auto* page = new QWidget(this);
    auto* form = new QFormLayout(page);
    QSettings s;

    m_fpsSpin = new QDoubleSpinBox(page);
    m_fpsSpin->setRange(0.5, 120.0);
    m_fpsSpin->setDecimals(1);
    m_fpsSpin->setValue(s.value(keys::kAnimDefaultFps, 10.0).toDouble());

    m_loopCheck = new QCheckBox(trKey(QStringLiteral("anim.loop")), page);
    m_loopCheck->setChecked(s.value(keys::kAnimDefaultLoop, true).toBool());

    m_intervalsCheck = new QCheckBox(trKey(QStringLiteral("timeline.use_intervals")), page);
    m_intervalsCheck->setChecked(s.value(keys::kAnimUseIntervals, false).toBool());

    form->addRow(trKey(QStringLiteral("pref.default_fps")), m_fpsSpin);
    form->addRow(QString(), m_loopCheck);
    form->addRow(QString(), m_intervalsCheck);
    return page;
}

QWidget* PreferencesDialog::buildShortcutsPage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);

    auto* topRow = new QHBoxLayout();
    m_shortcutFilter = new QLineEdit(page);
    m_shortcutFilter->setPlaceholderText(trKey(QStringLiteral("pref.shortcut_search")));
    auto* resetBtn = new QPushButton(trKey(QStringLiteral("pref.shortcut_reset_all")), page);
    topRow->addWidget(m_shortcutFilter, 1);
    topRow->addWidget(resetBtn);
    layout->addLayout(topRow);

    m_shortcutTable = new QTableWidget(page);
    m_shortcutTable->setColumnCount(3);
    m_shortcutTable->setHorizontalHeaderLabels({
        trKey(QStringLiteral("pref.shortcut_category")),
        trKey(QStringLiteral("pref.shortcut_command")),
        trKey(QStringLiteral("pref.shortcut_key"))
    });
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_shortcutTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_shortcutTable->verticalHeader()->setVisible(false);
    layout->addWidget(m_shortcutTable, 1);

    m_shortcutWarnLabel = new QLabel(page);
    m_shortcutWarnLabel->setWordWrap(true);
    layout->addWidget(m_shortcutWarnLabel);

    connect(m_shortcutFilter, &QLineEdit::textChanged, this, &PreferencesDialog::filterShortcuts);
    connect(resetBtn, &QPushButton::clicked, this, &PreferencesDialog::resetAllShortcuts);

    populateShortcutsTable();
    return page;
}

void PreferencesDialog::populateShortcutsTable() {
    if (!m_shortcuts) return;
    const auto& entries = m_shortcuts->entries();
    m_shortcutTable->setRowCount(static_cast<int>(entries.size()));

    for (int r = 0; r < static_cast<int>(entries.size()); ++r) {
        const auto& e = entries[r];
        auto* catItem = new QTableWidgetItem(trKey(e.categoryKey));
        catItem->setFlags(catItem->flags() & ~Qt::ItemIsEditable);
        auto* cmdItem = new QTableWidgetItem(trKey(e.labelKey));
        cmdItem->setFlags(cmdItem->flags() & ~Qt::ItemIsEditable);
        cmdItem->setData(Qt::UserRole, e.id);

        m_shortcutTable->setItem(r, 0, catItem);
        m_shortcutTable->setItem(r, 1, cmdItem);

        auto* edit = new QKeySequenceEdit(e.currentShortcut, m_shortcutTable);
#if QT_VERSION >= QT_VERSION_CHECK(6, 4, 0)
        edit->setClearButtonEnabled(true);
#endif
        connect(edit, &QKeySequenceEdit::keySequenceChanged, this, [this, id = e.id, edit](const QKeySequence& seq) {
            if (!m_shortcuts) return;
            const QString conflict = m_shortcuts->findConflict(id, seq);
            if (!conflict.isEmpty()) {
                m_shortcutWarnLabel->setText(
                    trKey(QStringLiteral("pref.shortcut_conflict")).arg(seq.toString(), conflict));
            } else {
                m_shortcutWarnLabel->clear();
            }
            m_shortcuts->setShortcut(id, seq);
        });
        m_shortcutTable->setCellWidget(r, 2, edit);
    }
}

void PreferencesDialog::filterShortcuts(const QString& text) {
    const QString needle = text.trimmed().toLower();
    for (int r = 0; r < m_shortcutTable->rowCount(); ++r) {
        const QString cat = m_shortcutTable->item(r, 0)->text().toLower();
        const QString cmd = m_shortcutTable->item(r, 1)->text().toLower();
        const bool match = needle.isEmpty() || cat.contains(needle) || cmd.contains(needle);
        m_shortcutTable->setRowHidden(r, !match);
    }
}

void PreferencesDialog::resetAllShortcuts() {
    if (!m_shortcuts) return;
    m_shortcuts->resetAllToDefaults();
    m_shortcutWarnLabel->clear();
    populateShortcutsTable();
}

QWidget* PreferencesDialog::buildFileAssocPage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);

    auto* info = new QLabel(
        QStringLiteral("%1: %2\n\n%3")
            .arg(trKey(QStringLiteral("pref.platform")),
                 PlatformIntegration::platformName(),
                 trKey(QStringLiteral("pref.file_assoc_desc"))),
        page);
    info->setWordWrap(true);
    layout->addWidget(info);

    auto* regBtn = new QPushButton(trKey(QStringLiteral("pref.register_spr")), page);
    regBtn->setEnabled(PlatformIntegration::supportsFileAssociationRegistration());
    layout->addWidget(regBtn, 0, Qt::AlignLeft);

    auto* statusLbl = new QLabel(page);
    statusLbl->setWordWrap(true);
    layout->addWidget(statusLbl);
    layout->addStretch();

    connect(regBtn, &QPushButton::clicked, this, [statusLbl]() {
        QString msg;
        PlatformIntegration::registerSprFileAssociation(&msg);
        statusLbl->setText(msg);
    });

    return page;
}

void PreferencesDialog::applyChanges() {
    QSettings s;
    s.setValue(keys::kMaxRecentFiles, m_maxRecentSpin->value());
    s.setValue(keys::kConfirmUnsaved, m_confirmUnsavedCheck->isChecked());

    const auto themeMode = static_cast<ThemeMode>(m_themeCombo->currentData().toInt());
    s.setValue(keys::kThemeMode, static_cast<int>(themeMode));
    ThemeManager::instance().setThemeMode(themeMode);

    const QString lang = m_langCombo->currentData().toString();
    if (!lang.isEmpty()) {
        s.setValue(keys::kLanguage, lang);
        TranslationManager::instance().setLanguage(lang);
    }

    s.setValue(keys::kEditorDefaultBrush, m_defaultBrushSpin->value());

    s.setValue(keys::kCanvasBgMode, m_bgModeCombo->currentData().toInt());
    s.setValue(keys::kCanvasCustomBg, m_customBgColor.name());
    s.setValue(keys::kCanvasCheckerSize, m_checkerSpin->value());
    s.setValue(keys::kCanvasShowGrid, m_gridCheck->isChecked());
    s.setValue(keys::kCanvasShowBounds, m_boundsCheck->isChecked());
    s.setValue(keys::kCanvasShowOrigin, m_originCheck->isChecked());

    s.setValue(keys::kAnimDefaultFps, m_fpsSpin->value());
    s.setValue(keys::kAnimDefaultLoop, m_loopCheck->isChecked());
    s.setValue(keys::kAnimUseIntervals, m_intervalsCheck->isChecked());

    emit editorSettingsChanged();
    emit canvasSettingsChanged();
    emit animationSettingsChanged();
}

} // namespace gss
