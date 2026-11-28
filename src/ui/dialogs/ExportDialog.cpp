#include "ExportDialog.h"
#include "../../localization/TranslationManager.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace gss {

ExportDialog::ExportDialog(const SpriteData& sprite,
                           int currentFrame,
                           const QList<int>& selectedFrames,
                           bool defaultSpriteSheet,
                           QWidget* parent)
    : QDialog(parent),
      m_sprite(sprite),
      m_currentFrame(currentFrame),
      m_selectedFrames(selectedFrames) {
    setWindowTitle(trKey(QStringLiteral("dialog.export.title")));
    setMinimumWidth(460);

    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();

    m_scopeCombo = new QComboBox(this);
    m_scopeCombo->addItem(trKey(QStringLiteral("export.scope_current")), static_cast<int>(Scope::CurrentFrame));
    m_scopeCombo->addItem(trKey(QStringLiteral("export.scope_selected")), static_cast<int>(Scope::SelectedFrames));
    m_scopeCombo->addItem(trKey(QStringLiteral("export.scope_all")), static_cast<int>(Scope::AllFrames));
    m_scopeCombo->addItem(trKey(QStringLiteral("export.scope_sheet")), static_cast<int>(Scope::SpriteSheet));
    if (defaultSpriteSheet) {
        m_scopeCombo->setCurrentIndex(3);
    }

    m_formatCombo = new QComboBox(this);
    m_formatCombo->addItem(QStringLiteral("PNG (*.png)"), static_cast<int>(ImageFormat::Png));
    m_formatCombo->addItem(QStringLiteral("BMP (*.bmp)"), static_cast<int>(ImageFormat::Bmp));
    m_formatCombo->addItem(QStringLiteral("TGA (*.tga)"), static_cast<int>(ImageFormat::Tga));

    auto* destRow = new QHBoxLayout();
    m_destEdit = new QLineEdit(this);
    auto* browseBtn = new QPushButton(trKey(QStringLiteral("common.browse")), this);
    destRow->addWidget(m_destEdit, 1);
    destRow->addWidget(browseBtn);

    m_prefixEdit = new QLineEdit(QStringLiteral("frame_"), this);

    m_colsSpin = new QSpinBox(this);
    m_colsSpin->setRange(1, 256);
    m_colsSpin->setValue(std::max(1, static_cast<int>(std::ceil(std::sqrt(m_sprite.totalDisplayFrames())))));

    m_padSpin = new QSpinBox(this);
    m_padSpin->setRange(0, 64);
    m_padSpin->setValue(0);

    m_sidecarCheck = new QCheckBox(trKey(QStringLiteral("export.write_sidecar")), this);
    m_sidecarCheck->setChecked(true);

    form->addRow(trKey(QStringLiteral("export.scope")), m_scopeCombo);
    form->addRow(trKey(QStringLiteral("export.format")), m_formatCombo);
    form->addRow(trKey(QStringLiteral("export.destination")), destRow);
    form->addRow(trKey(QStringLiteral("export.prefix")), m_prefixEdit);
    form->addRow(trKey(QStringLiteral("import.columns")), m_colsSpin);
    form->addRow(trKey(QStringLiteral("export.padding")), m_padSpin);
    form->addRow(QString(), m_sidecarCheck);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (m_destEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, windowTitle(), trKey(QStringLiteral("export.error_no_dest")));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    connect(browseBtn, &QPushButton::clicked, this, &ExportDialog::browseDestination);
    connect(m_scopeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &ExportDialog::updateControlStates);
    updateControlStates();
}

void ExportDialog::browseDestination() {
    const Scope sc = exportScope();
    const QString ext = ImageIO::formatExtension(imageFormat());

    if (sc == Scope::CurrentFrame || sc == Scope::SpriteSheet) {
        const QString filter = QStringLiteral("Image (*.%1);;PNG (*.png);;BMP (*.bmp);;TGA (*.tga)").arg(ext);
        const QString file = QFileDialog::getSaveFileName(this, windowTitle(), m_destEdit->text(), filter);
        if (!file.isEmpty()) m_destEdit->setText(file);
    } else {
        const QString dir = QFileDialog::getExistingDirectory(this, windowTitle(), m_destEdit->text());
        if (!dir.isEmpty()) m_destEdit->setText(dir);
    }
}

void ExportDialog::updateControlStates() {
    const Scope sc = exportScope();
    const bool isMulti = (sc == Scope::SelectedFrames || sc == Scope::AllFrames);
    const bool isSheet = (sc == Scope::SpriteSheet);
    m_prefixEdit->setEnabled(isMulti);
    m_colsSpin->setEnabled(isSheet);
    m_padSpin->setEnabled(isSheet);
}

ExportDialog::Scope ExportDialog::exportScope() const {
    return static_cast<Scope>(m_scopeCombo->currentData().toInt());
}

ImageFormat ExportDialog::imageFormat() const {
    return static_cast<ImageFormat>(m_formatCombo->currentData().toInt());
}

QString ExportDialog::destinationPath() const {
    return m_destEdit->text().trimmed();
}

QString ExportDialog::filePrefix() const {
    return m_prefixEdit->text().trimmed().isEmpty() ? QStringLiteral("frame_") : m_prefixEdit->text().trimmed();
}

int ExportDialog::sheetColumns() const { return m_colsSpin->value(); }
int ExportDialog::sheetPadding() const { return m_padSpin->value(); }
bool ExportDialog::exportMetadataSidecar() const { return m_sidecarCheck->isChecked(); }

std::vector<int> ExportDialog::resolvedFrameIndices() const {
    std::vector<int> out;
    const int total = m_sprite.totalDisplayFrames();
    switch (exportScope()) {
        case Scope::CurrentFrame:
            if (m_currentFrame >= 0 && m_currentFrame < total) out.push_back(m_currentFrame);
            break;
        case Scope::SelectedFrames:
            for (int idx : m_selectedFrames) {
                if (idx >= 0 && idx < total) out.push_back(idx);
            }
            if (out.empty() && m_currentFrame >= 0 && m_currentFrame < total) {
                out.push_back(m_currentFrame);
            }
            break;
        case Scope::AllFrames:
        case Scope::SpriteSheet:
            out.reserve(static_cast<size_t>(total));
            for (int i = 0; i < total; ++i) out.push_back(i);
            break;
    }
    return out;
}

} // namespace gss
