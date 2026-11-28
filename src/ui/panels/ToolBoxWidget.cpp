#include "ToolBoxWidget.h"
#include "../widgets/IconHelper.h"
#include "../../localization/TranslationManager.h"

#include <QColorDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPixmap>
#include <QVBoxLayout>

namespace gss {

ToolBoxWidget::ToolBoxWidget(QWidget* parent)
    : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(8);

    m_toolGroup = new QButtonGroup(this);
    m_toolGroup->setExclusive(true);

    auto* grid = new QGridLayout();
    grid->setSpacing(4);

    const std::vector<std::tuple<EditorTool, QString, QString>> defs = {
        {EditorTool::Pencil,          QStringLiteral("pencil"),      QStringLiteral("tool.pencil")},
        {EditorTool::Eraser,          QStringLiteral("eraser"),      QStringLiteral("tool.eraser")},
        {EditorTool::Eyedropper,      QStringLiteral("eyedropper"),  QStringLiteral("tool.eyedropper")},
        {EditorTool::PaintBucket,     QStringLiteral("bucket"),      QStringLiteral("tool.bucket")},
        {EditorTool::Line,            QStringLiteral("line"),        QStringLiteral("tool.line")},
        {EditorTool::Rectangle,       QStringLiteral("rect"),        QStringLiteral("tool.rect")},
        {EditorTool::FilledRectangle, QStringLiteral("filled_rect"), QStringLiteral("tool.filled_rect")},
        {EditorTool::Selection,       QStringLiteral("select"),      QStringLiteral("tool.select")},
        {EditorTool::Move,            QStringLiteral("move"),        QStringLiteral("tool.move")},
        {EditorTool::Crop,            QStringLiteral("crop"),        QStringLiteral("tool.crop")}
    };

    for (size_t i = 0; i < defs.size(); ++i) {
        const auto& [tool, iconName, key] = defs[i];
        auto* btn = new QToolButton(this);
        btn->setCheckable(true);
        btn->setIconSize(QSize(20, 20));
        btn->setMinimumSize(34, 34);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_toolGroup->addButton(btn, static_cast<int>(tool));
        grid->addWidget(btn, static_cast<int>(i / 2), static_cast<int>(i % 2));
        m_buttons.push_back({tool, iconName, key, btn});
    }
    m_buttons.front().button->setChecked(true);

    root->addLayout(grid);

    // Brush size
    auto* brushRow = new QHBoxLayout();
    m_brushLabel = new QLabel(this);
    m_brushSpin = new QSpinBox(this);
    m_brushSpin->setRange(1, 32);
    m_brushSpin->setValue(1);
    brushRow->addWidget(m_brushLabel);
    brushRow->addWidget(m_brushSpin);
    root->addLayout(brushRow);

    // FG / BG swatches
    auto* swatchRow = new QHBoxLayout();
    swatchRow->setSpacing(4);
    m_fgSwatch = new QToolButton(this);
    m_bgSwatch = new QToolButton(this);
    m_swapBtn = new QToolButton(this);
    m_fgSwatch->setFixedSize(28, 28);
    m_bgSwatch->setFixedSize(28, 28);
    m_swapBtn->setFixedSize(24, 24);
    m_swapBtn->setAutoRaise(true);

    swatchRow->addWidget(m_fgSwatch);
    swatchRow->addWidget(m_bgSwatch);
    swatchRow->addWidget(m_swapBtn);
    swatchRow->addStretch();
    root->addLayout(swatchRow);
    root->addStretch();

    connect(m_toolGroup, &QButtonGroup::idClicked, this, [this](int id) {
        emit toolSelected(static_cast<EditorTool>(id));
    });
    connect(m_brushSpin, qOverload<int>(&QSpinBox::valueChanged), this, &ToolBoxWidget::brushSizeChanged);
    connect(m_fgSwatch, &QToolButton::clicked, this, [this]() {
        if (!m_doc) return;
        const QColor chosen = QColorDialog::getColor(
            m_doc->primaryColor(), this, trKey(QStringLiteral("palette.pick_fg")));
        if (chosen.isValid()) {
            m_doc->setPrimaryColor(chosen);
        }
    });
    connect(m_bgSwatch, &QToolButton::clicked, this, [this]() {
        if (!m_doc) return;
        const QColor chosen = QColorDialog::getColor(
            m_doc->secondaryColor(), this, trKey(QStringLiteral("palette.pick_bg")));
        if (chosen.isValid()) {
            m_doc->setSecondaryColor(chosen);
        }
    });
    connect(m_swapBtn, &QToolButton::clicked, this, [this]() {
        if (m_doc) m_doc->swapPrimarySecondaryColors();
    });

    retranslateUi();
    updateColorSwatches();
}

void ToolBoxWidget::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) disconnect(m_doc, nullptr, this, nullptr);
    m_doc = doc;
    if (m_doc) {
        connect(m_doc, &SpriteDocument::activeColorsChanged, this, &ToolBoxWidget::updateColorSwatches);
        connect(m_doc, &SpriteDocument::paletteChanged, this, &ToolBoxWidget::updateColorSwatches);
    }
    updateColorSwatches();
}

void ToolBoxWidget::setActiveTool(EditorTool tool) {
    if (QAbstractButton* btn = m_toolGroup->button(static_cast<int>(tool))) {
        btn->setChecked(true);
    }
}

void ToolBoxWidget::setBrushSize(int size) {
    if (m_brushSpin->value() != size) {
        m_brushSpin->setValue(size);
    }
}

void ToolBoxWidget::updateColorSwatches() {
    auto makeSwatch = [](const QColor& c) {
        QPixmap pm(22, 22);
        pm.fill(c);
        QPainter p(&pm);
        p.setPen(QColor(0, 0, 0, 90));
        p.drawRect(0, 0, 21, 21);
        return QIcon(pm);
    };

    const bool hasDoc = (m_doc != nullptr);
    m_fgSwatch->setEnabled(hasDoc);
    m_bgSwatch->setEnabled(hasDoc);
    m_swapBtn->setEnabled(hasDoc);

    if (!m_doc) {
        m_fgSwatch->setIcon(makeSwatch(Qt::white));
        m_bgSwatch->setIcon(makeSwatch(Qt::black));
        m_fgSwatch->setToolTip(trKey(QStringLiteral("tool.fg_tooltip")));
        m_bgSwatch->setToolTip(trKey(QStringLiteral("tool.bg_tooltip")));
        return;
    }

    const QColor fg = m_doc->primaryColor();
    const QColor bg = m_doc->secondaryColor();
    m_fgSwatch->setIcon(makeSwatch(fg));
    m_bgSwatch->setIcon(makeSwatch(bg));

    if (m_doc->hasCustomPrimaryColor()) {
        m_fgSwatch->setToolTip(
            QStringLiteral("%1\nRGB(%2, %3, %4)")
                .arg(trKey(QStringLiteral("tool.fg_tooltip")))
                .arg(fg.red()).arg(fg.green()).arg(fg.blue()));
    } else {
        m_fgSwatch->setToolTip(
            QStringLiteral("%1\n#%2 (%3, %4, %5)")
                .arg(trKey(QStringLiteral("tool.fg_tooltip")))
                .arg(m_doc->primaryColorIndex())
                .arg(fg.red()).arg(fg.green()).arg(fg.blue()));
    }

    if (m_doc->hasCustomSecondaryColor()) {
        m_bgSwatch->setToolTip(
            QStringLiteral("%1\nRGB(%2, %3, %4)")
                .arg(trKey(QStringLiteral("tool.bg_tooltip")))
                .arg(bg.red()).arg(bg.green()).arg(bg.blue()));
    } else {
        m_bgSwatch->setToolTip(
            QStringLiteral("%1\n#%2 (%3, %4, %5)")
                .arg(trKey(QStringLiteral("tool.bg_tooltip")))
                .arg(m_doc->secondaryColorIndex())
                .arg(bg.red()).arg(bg.green()).arg(bg.blue()));
    }
}

void ToolBoxWidget::retranslateUi() {
    for (const auto& b : m_buttons) {
        b.button->setIcon(IconHelper::icon(b.iconName, this));
        b.button->setToolTip(trKey(b.labelKey));
    }
    m_brushLabel->setText(trKey(QStringLiteral("tool.brush_size")));
    m_swapBtn->setIcon(IconHelper::icon(QStringLiteral("swap"), this));
    m_swapBtn->setToolTip(trKey(QStringLiteral("palette.swap")));
    updateColorSwatches();
}

} // namespace gss
