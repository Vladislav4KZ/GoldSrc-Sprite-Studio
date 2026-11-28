#include "PropertiesPanelWidget.h"
#include "../../localization/TranslationManager.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QVBoxLayout>

namespace gss {

PropertiesPanelWidget::PropertiesPanelWidget(QWidget* parent)
    : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(2, 2, 2, 2);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* container = new QWidget(scroll);
    auto* root = new QVBoxLayout(container);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(6);

    // Sprite group
    m_spriteGroup = new QGroupBox(container);
    auto* sForm = new QFormLayout(m_spriteGroup);
    sForm->setVerticalSpacing(4);
    sForm->setHorizontalSpacing(8);
    sForm->setContentsMargins(8, 8, 8, 8);

    m_typeLabel = new QLabel(m_spriteGroup);
    m_typeCombo = new QComboBox(m_spriteGroup);
    m_typeCombo->addItem(QStringLiteral("VP Parallel Upright (0)"), static_cast<int>(SpriteType::VpParallelUpright));
    m_typeCombo->addItem(QStringLiteral("Facing Upright (1)"), static_cast<int>(SpriteType::FacingUpright));
    m_typeCombo->addItem(QStringLiteral("VP Parallel (2)"), static_cast<int>(SpriteType::VpParallel));
    m_typeCombo->addItem(QStringLiteral("Oriented (3)"), static_cast<int>(SpriteType::Oriented));
    m_typeCombo->addItem(QStringLiteral("VP Parallel Oriented (4)"), static_cast<int>(SpriteType::VpParallelOriented));

    m_texLabel = new QLabel(m_spriteGroup);
    m_texCombo = new QComboBox(m_spriteGroup);
    m_texCombo->addItem(QStringLiteral("Normal (0)"), static_cast<int>(SpriteTexFormat::Normal));
    m_texCombo->addItem(QStringLiteral("Additive (1)"), static_cast<int>(SpriteTexFormat::Additive));
    m_texCombo->addItem(QStringLiteral("IndexAlpha (2)"), static_cast<int>(SpriteTexFormat::IndexAlpha));
    m_texCombo->addItem(QStringLiteral("AlphaTest (3)"), static_cast<int>(SpriteTexFormat::AlphaTest));

    m_syncLabel = new QLabel(m_spriteGroup);
    m_syncCombo = new QComboBox(m_spriteGroup);
    m_syncCombo->addItem(QStringLiteral("Sync (0)"), static_cast<int>(SpriteSyncType::Sync));
    m_syncCombo->addItem(QStringLiteral("Random (1)"), static_cast<int>(SpriteSyncType::Rand));

    m_radiusLabel = new QLabel(m_spriteGroup);
    m_radiusSpin = new QDoubleSpinBox(m_spriteGroup);
    m_radiusSpin->setRange(0.0, 100000.0);
    m_radiusSpin->setDecimals(2);

    m_beamLabel = new QLabel(m_spriteGroup);
    m_beamSpin = new QDoubleSpinBox(m_spriteGroup);
    m_beamSpin->setRange(-100000.0, 100000.0);
    m_beamSpin->setDecimals(2);

    m_maxSizeLabel = new QLabel(m_spriteGroup);
    auto* sizeRow = new QHBoxLayout();
    m_maxWSpin = new QSpinBox(m_spriteGroup);
    m_maxWSpin->setRange(0, 8192);
    m_maxHSpin = new QSpinBox(m_spriteGroup);
    m_maxHSpin->setRange(0, 8192);
    sizeRow->addWidget(m_maxWSpin);
    sizeRow->addWidget(new QLabel(QStringLiteral("x"), m_spriteGroup));
    sizeRow->addWidget(m_maxHSpin);

    m_frameCountLabel = new QLabel(m_spriteGroup);
    m_frameCountVal = new QLabel(m_spriteGroup);

    m_recalcBtn = new QPushButton(m_spriteGroup);

    sForm->addRow(m_typeLabel, m_typeCombo);
    sForm->addRow(m_texLabel, m_texCombo);
    sForm->addRow(m_syncLabel, m_syncCombo);
    sForm->addRow(m_radiusLabel, m_radiusSpin);
    sForm->addRow(m_beamLabel, m_beamSpin);
    sForm->addRow(m_maxSizeLabel, sizeRow);
    sForm->addRow(m_frameCountLabel, m_frameCountVal);
    sForm->addRow(QString(), m_recalcBtn);
    root->addWidget(m_spriteGroup);

    // Frame group
    m_frameGroup = new QGroupBox(container);
    auto* fForm = new QFormLayout(m_frameGroup);
    fForm->setVerticalSpacing(4);
    fForm->setHorizontalSpacing(8);
    fForm->setContentsMargins(8, 8, 8, 8);

    m_frameSizeLabel = new QLabel(m_frameGroup);
    m_frameSizeVal = new QLabel(m_frameGroup);

    m_originXLabel = new QLabel(m_frameGroup);
    m_originXSpin = new QSpinBox(m_frameGroup);
    m_originXSpin->setRange(-8192, 8192);

    m_originYLabel = new QLabel(m_frameGroup);
    m_originYSpin = new QSpinBox(m_frameGroup);
    m_originYSpin->setRange(-8192, 8192);

    m_intervalLabel = new QLabel(m_frameGroup);
    m_intervalSpin = new QDoubleSpinBox(m_frameGroup);
    m_intervalSpin->setRange(0.001, 60.0);
    m_intervalSpin->setDecimals(3);
    m_intervalSpin->setSingleStep(0.05);

    m_groupInfoLabel = new QLabel(m_frameGroup);
    m_groupInfoVal = new QLabel(m_frameGroup);
    m_centerOriginBtn = new QPushButton(m_frameGroup);

    fForm->addRow(m_frameSizeLabel, m_frameSizeVal);
    fForm->addRow(m_originXLabel, m_originXSpin);
    fForm->addRow(m_originYLabel, m_originYSpin);
    fForm->addRow(m_intervalLabel, m_intervalSpin);
    fForm->addRow(m_groupInfoLabel, m_groupInfoVal);
    fForm->addRow(QString(), m_centerOriginBtn);
    root->addWidget(m_frameGroup);

    root->addStretch();
    scroll->setWidget(container);
    outer->addWidget(scroll);

    // Signals
    connect(m_typeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PropertiesPanelWidget::applySpriteChanges);
    connect(m_texCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PropertiesPanelWidget::applySpriteChanges);
    connect(m_syncCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PropertiesPanelWidget::applySpriteChanges);
    connect(m_radiusSpin, &QDoubleSpinBox::editingFinished, this, &PropertiesPanelWidget::applySpriteChanges);
    connect(m_beamSpin, &QDoubleSpinBox::editingFinished, this, &PropertiesPanelWidget::applySpriteChanges);
    connect(m_maxWSpin, &QSpinBox::editingFinished, this, &PropertiesPanelWidget::applySpriteChanges);
    connect(m_maxHSpin, &QSpinBox::editingFinished, this, &PropertiesPanelWidget::applySpriteChanges);

    connect(m_recalcBtn, &QPushButton::clicked, this, [this]() {
        if (!m_doc) return;
        SpriteData copy = m_doc->sprite();
        copy.recalculateBounds();
        m_doc->updateSpriteMetadata(copy.type, copy.texFormat, copy.syncType,
                                    copy.boundingRadius, copy.maxWidth, copy.maxHeight,
                                    copy.beamLength, QStringLiteral("Recalculate Bounds"));
    });

    connect(m_originXSpin, &QSpinBox::editingFinished, this, &PropertiesPanelWidget::applyFrameChanges);
    connect(m_originYSpin, &QSpinBox::editingFinished, this, &PropertiesPanelWidget::applyFrameChanges);
    connect(m_intervalSpin, &QDoubleSpinBox::editingFinished, this, &PropertiesPanelWidget::applyFrameChanges);

    connect(m_centerOriginBtn, &QPushButton::clicked, this, [this]() {
        if (!m_doc || !m_doc->currentFrame()) return;
        const SpriteSubFrame* sub = m_doc->currentFrame();
        m_doc->updateFrameProperties(m_doc->currentFrameIndex(),
                                     -(sub->width / 2),
                                     sub->height / 2,
                                     m_doc->sprite().displayFrameDuration(m_doc->currentFrameIndex()),
                                     QStringLiteral("Center Frame Origin"));
    });

    retranslateUi();
}

void PropertiesPanelWidget::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) disconnect(m_doc, nullptr, this, nullptr);
    m_doc = doc;
    if (m_doc) {
        connect(m_doc, &SpriteDocument::metadataChanged, this, &PropertiesPanelWidget::refreshFromDocument);
        connect(m_doc, &SpriteDocument::frameListChanged, this, &PropertiesPanelWidget::refreshFromDocument);
        connect(m_doc, &SpriteDocument::currentFrameChanged, this, &PropertiesPanelWidget::refreshFromDocument);
    }
    refreshFromDocument();
}

void PropertiesPanelWidget::refreshFromDocument() {
    m_updating = true;
    const bool hasDoc = (m_doc != nullptr);
    m_spriteGroup->setEnabled(hasDoc);
    m_frameGroup->setEnabled(hasDoc);

    if (hasDoc) {
        const auto& s = m_doc->sprite();
        m_typeCombo->setCurrentIndex(m_typeCombo->findData(static_cast<int>(s.type)));
        m_texCombo->setCurrentIndex(m_texCombo->findData(static_cast<int>(s.texFormat)));
        m_syncCombo->setCurrentIndex(m_syncCombo->findData(static_cast<int>(s.syncType)));
        m_radiusSpin->setValue(s.boundingRadius);
        m_beamSpin->setValue(s.beamLength);
        m_maxWSpin->setValue(s.maxWidth);
        m_maxHSpin->setValue(s.maxHeight);
        m_frameCountVal->setText(QStringLiteral("%1 (%2 %3)")
                                     .arg(s.totalDisplayFrames())
                                     .arg(s.frames.size())
                                     .arg(trKey(QStringLiteral("prop.entries"))));

        const int cur = m_doc->currentFrameIndex();
        int ei = 0, si = 0;
        if (s.locateFlatFrame(cur, ei, si)) {
            const auto& entry = s.frames[ei];
            const auto& sub = entry.subFrames[si];
            m_frameSizeVal->setText(QStringLiteral("%1 x %2 px").arg(sub.width).arg(sub.height));
            m_originXSpin->setValue(sub.originX);
            m_originYSpin->setValue(sub.originY);
            m_intervalSpin->setValue(m_doc->sprite().displayFrameDuration(m_doc->currentFrameIndex()));
            m_groupInfoVal->setText(entry.isGroup()
                                        ? trKey(QStringLiteral("prop.group_frame")).arg(ei + 1).arg(si + 1).arg(entry.subFrames.size())
                                        : trKey(QStringLiteral("prop.single_frame")));
        }
    }
    m_updating = false;
}

void PropertiesPanelWidget::applySpriteChanges() {
    if (m_updating || !m_doc) return;
    const auto type = static_cast<SpriteType>(m_typeCombo->currentData().toInt());
    const auto tex = static_cast<SpriteTexFormat>(m_texCombo->currentData().toInt());
    const auto sync = static_cast<SpriteSyncType>(m_syncCombo->currentData().toInt());
    m_doc->updateSpriteMetadata(type, tex, sync,
                                static_cast<float>(m_radiusSpin->value()),
                                m_maxWSpin->value(),
                                m_maxHSpin->value(),
                                static_cast<float>(m_beamSpin->value()),
                                QStringLiteral("Edit Sprite Properties"));
}

void PropertiesPanelWidget::applyFrameChanges() {
    if (m_updating || !m_doc) return;
    m_doc->updateFrameProperties(m_doc->currentFrameIndex(),
                                 m_originXSpin->value(),
                                 m_originYSpin->value(),
                                 static_cast<float>(m_intervalSpin->value()),
                                 QStringLiteral("Edit Frame Properties"));
}

void PropertiesPanelWidget::retranslateUi() {
    m_spriteGroup->setTitle(trKey(QStringLiteral("prop.sprite_group")));
    m_typeLabel->setText(trKey(QStringLiteral("prop.sprite_type")));
    m_texLabel->setText(trKey(QStringLiteral("prop.tex_format")));
    m_syncLabel->setText(trKey(QStringLiteral("prop.sync_type")));
    m_radiusLabel->setText(trKey(QStringLiteral("prop.bounding_radius")));
    m_beamLabel->setText(trKey(QStringLiteral("prop.beam_length")));
    m_maxSizeLabel->setText(trKey(QStringLiteral("prop.max_dimensions")));
    m_frameCountLabel->setText(trKey(QStringLiteral("prop.frame_count")));
    m_recalcBtn->setText(trKey(QStringLiteral("prop.recalc_bounds")));

    m_frameGroup->setTitle(trKey(QStringLiteral("prop.frame_group")));
    m_frameSizeLabel->setText(trKey(QStringLiteral("prop.dimensions")));
    m_originXLabel->setText(trKey(QStringLiteral("prop.origin_x")));
    m_originYLabel->setText(trKey(QStringLiteral("prop.origin_y")));
    m_intervalLabel->setText(trKey(QStringLiteral("prop.interval")));
    m_groupInfoLabel->setText(trKey(QStringLiteral("prop.frame_structure")));
    m_centerOriginBtn->setText(trKey(QStringLiteral("prop.center_origin")));
    refreshFromDocument();
}

} // namespace gss
