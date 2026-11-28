#include "NewSpriteDialog.h"
#include "../../localization/TranslationManager.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>

namespace gss {

NewSpriteDialog::NewSpriteDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(trKey(QStringLiteral("dialog.new_sprite.title")));
    setMinimumWidth(340);

    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();

    m_widthSpin = new QSpinBox(this);
    m_widthSpin->setRange(1, 2048);
    m_widthSpin->setValue(64);

    m_heightSpin = new QSpinBox(this);
    m_heightSpin->setRange(1, 2048);
    m_heightSpin->setValue(64);

    m_framesSpin = new QSpinBox(this);
    m_framesSpin->setRange(1, 256);
    m_framesSpin->setValue(1);

    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItem(QStringLiteral("VP Parallel Upright (0)"), static_cast<int>(SpriteType::VpParallelUpright));
    m_typeCombo->addItem(QStringLiteral("Facing Upright (1)"), static_cast<int>(SpriteType::FacingUpright));
    m_typeCombo->addItem(QStringLiteral("VP Parallel (2)"), static_cast<int>(SpriteType::VpParallel));
    m_typeCombo->addItem(QStringLiteral("Oriented (3)"), static_cast<int>(SpriteType::Oriented));
    m_typeCombo->addItem(QStringLiteral("VP Parallel Oriented (4)"), static_cast<int>(SpriteType::VpParallelOriented));
    m_typeCombo->setCurrentIndex(2);

    m_texCombo = new QComboBox(this);
    m_texCombo->addItem(QStringLiteral("Normal (0)"), static_cast<int>(SpriteTexFormat::Normal));
    m_texCombo->addItem(QStringLiteral("Additive (1)"), static_cast<int>(SpriteTexFormat::Additive));
    m_texCombo->addItem(QStringLiteral("IndexAlpha (2)"), static_cast<int>(SpriteTexFormat::IndexAlpha));
    m_texCombo->addItem(QStringLiteral("AlphaTest (3)"), static_cast<int>(SpriteTexFormat::AlphaTest));
    m_texCombo->setCurrentIndex(3);

    form->addRow(trKey(QStringLiteral("dialog.new_sprite.width")), m_widthSpin);
    form->addRow(trKey(QStringLiteral("dialog.new_sprite.height")), m_heightSpin);
    form->addRow(trKey(QStringLiteral("dialog.new_sprite.frames")), m_framesSpin);
    form->addRow(trKey(QStringLiteral("prop.sprite_type")), m_typeCombo);
    form->addRow(trKey(QStringLiteral("prop.tex_format")), m_texCombo);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

int NewSpriteDialog::spriteWidth() const { return m_widthSpin->value(); }
int NewSpriteDialog::spriteHeight() const { return m_heightSpin->value(); }
int NewSpriteDialog::initialFrames() const { return m_framesSpin->value(); }
SpriteType NewSpriteDialog::spriteType() const { return static_cast<SpriteType>(m_typeCombo->currentData().toInt()); }
SpriteTexFormat NewSpriteDialog::texFormat() const { return static_cast<SpriteTexFormat>(m_texCombo->currentData().toInt()); }

} // namespace gss
