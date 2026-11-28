#include "PaletteWidget.h"
#include "../../localization/TranslationManager.h"

#include <QColorDialog>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>
#include <algorithm>

namespace gss {

PaletteGridCanvas::PaletteGridCanvas(QWidget* parent)
    : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void PaletteGridCanvas::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) {
        disconnect(m_doc, nullptr, this, nullptr);
    }
    m_doc = doc;
    if (m_doc) {
        connect(m_doc, &SpriteDocument::paletteChanged, this, QOverload<>::of(&QWidget::update));
        connect(m_doc, &SpriteDocument::activeColorsChanged, this, QOverload<>::of(&QWidget::update));
        connect(m_doc, &SpriteDocument::metadataChanged, this, QOverload<>::of(&QWidget::update));
    }
    update();
}

QSize PaletteGridCanvas::sizeHint() const {
    return QSize(176, 176);
}

QSize PaletteGridCanvas::minimumSizeHint() const {
    return QSize(128, 128);
}

int PaletteGridCanvas::indexAtPos(const QPoint& pos) const {
    const int size = std::min(width(), height());
    const int cell = std::max(8, size / 16);
    const int xOffset = (width() - cell * 16) / 2;
    const int col = (pos.x() - xOffset) / cell;
    const int row = pos.y() / cell;
    if (col < 0 || col >= 16 || row < 0 || row >= 16) return -1;
    return row * 16 + col;
}

void PaletteGridCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    const int size = std::min(width(), height());
    const int cell = std::max(8, size / 16);
    const int xOffset = (width() - cell * 16) / 2;

    if (!m_doc) {
        p.fillRect(rect(), palette().color(QPalette::Base));
        return;
    }

    const auto& sprite = m_doc->sprite();
    const bool alphaTest = (sprite.texFormat == SpriteTexFormat::AlphaTest);
    const uint8_t primary = m_doc->primaryColorIndex();
    const uint8_t secondary = m_doc->secondaryColorIndex();

    for (int i = 0; i < 256; ++i) {
        const int r = i / 16;
        const int c = i % 16;
        const QRect cr(xOffset + c * cell, r * cell, cell - 1, cell - 1);

        if (i < sprite.paletteCount) {
            const RgbColor col = sprite.palette[i];
            p.fillRect(cr, QColor(col.r, col.g, col.b));
        } else {
            p.fillRect(cr, Qt::black);
        }

        if (alphaTest && i == 255) {
            p.setPen(QPen(Qt::white, 1));
            p.drawLine(cr.topLeft(), cr.bottomRight());
            p.drawLine(cr.topRight(), cr.bottomLeft());
        }

        if (!m_doc->hasCustomSecondaryColor() && i == secondary) {
            p.setPen(QPen(QColor(240, 170, 40), 2));
            p.drawRect(cr.adjusted(1, 1, -1, -1));
        }
        if (!m_doc->hasCustomPrimaryColor() && i == primary) {
            p.setPen(QPen(Qt::white, 2));
            p.drawRect(cr);
            p.setPen(QPen(Qt::black, 1));
            p.drawRect(cr.adjusted(1, 1, -1, -1));
        }
        if (i == m_hoverIndex && i != primary) {
            p.setPen(QPen(QColor(255, 255, 255, 160), 1));
            p.drawRect(cr);
        }
    }
}

void PaletteGridCanvas::mousePressEvent(QMouseEvent* event) {
    if (!m_doc) return;
    const int idx = indexAtPos(event->pos());
    if (idx < 0) return;

    if (event->button() == Qt::LeftButton) {
        m_doc->setPrimaryColorIndex(static_cast<uint8_t>(idx));
    } else if (event->button() == Qt::RightButton) {
        m_doc->setSecondaryColorIndex(static_cast<uint8_t>(idx));
    }
}

void PaletteGridCanvas::mouseDoubleClickEvent(QMouseEvent* event) {
    if (!m_doc || event->button() != Qt::LeftButton) return;
    const int idx = indexAtPos(event->pos());
    if (idx >= 0) {
        emit colorDoubleClicked(idx);
    }
}

void PaletteGridCanvas::mouseMoveEvent(QMouseEvent* event) {
    const int idx = indexAtPos(event->pos());
    if (idx != m_hoverIndex) {
        m_hoverIndex = idx;
        emit colorHovered(idx);
        update();
    }
}

void PaletteGridCanvas::leaveEvent(QEvent*) {
    m_hoverIndex = -1;
    emit colorHovered(-1);
    update();
}

PaletteWidget::PaletteWidget(QWidget* parent)
    : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 4, 6, 4);
    root->setSpacing(4);

    m_grid = new PaletteGridCanvas(this);
    root->addWidget(m_grid);

    m_infoLabel = new QLabel(this);
    m_infoLabel->setWordWrap(true);
    m_hoverLabel = new QLabel(this);
    root->addWidget(m_infoLabel);
    root->addWidget(m_hoverLabel);

    auto* btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(4);
    m_loadBtn = new QPushButton(this);
    m_saveBtn = new QPushButton(this);
    m_genBtn = new QPushButton(this);
    btnLayout->addWidget(m_loadBtn);
    btnLayout->addWidget(m_saveBtn);
    btnLayout->addWidget(m_genBtn);
    root->addLayout(btnLayout);
    root->addStretch();

    connect(m_grid, &PaletteGridCanvas::colorDoubleClicked, this, &PaletteWidget::editColorAtIndex);
    connect(m_grid, &PaletteGridCanvas::colorHovered, this, [this](int idx) {
        if (!m_doc || idx < 0) {
            m_hoverLabel->setText(trKey(QStringLiteral("palette.hint")));
            return;
        }
        const RgbColor c = m_doc->sprite().palette[idx];
        const QColor qc(c.r, c.g, c.b);
        m_hoverLabel->setText(QStringLiteral("#%1 | RGB(%2, %3, %4) | %5")
                                  .arg(idx)
                                  .arg(c.r)
                                  .arg(c.g)
                                  .arg(c.b)
                                  .arg(qc.name().toUpper()));
    });

    connect(m_loadBtn, &QPushButton::clicked, this, &PaletteWidget::loadPaletteRequested);
    connect(m_saveBtn, &QPushButton::clicked, this, &PaletteWidget::savePaletteRequested);
    connect(m_genBtn, &QPushButton::clicked, this, &PaletteWidget::generatePaletteRequested);

    retranslateUi();
}

void PaletteWidget::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) {
        disconnect(m_doc, nullptr, this, nullptr);
    }
    m_doc = doc;
    m_grid->setDocument(doc);
    if (m_doc) {
        connect(m_doc, &SpriteDocument::activeColorsChanged, this, &PaletteWidget::updateInfoLabels);
        connect(m_doc, &SpriteDocument::paletteChanged, this, &PaletteWidget::updateInfoLabels);
        connect(m_doc, &SpriteDocument::metadataChanged, this, &PaletteWidget::updateInfoLabels);
    }
    updateInfoLabels();
}

void PaletteWidget::editColorAtIndex(int index) {
    if (!m_doc || index < 0 || index >= 256) return;
    const RgbColor cur = m_doc->sprite().palette[index];
    const QColor chosen = QColorDialog::getColor(
        QColor(cur.r, cur.g, cur.b),
        this,
        QStringLiteral("%1 #%2").arg(trKey(QStringLiteral("palette.edit_color"))).arg(index));
    if (chosen.isValid()) {
        m_doc->setPaletteColor(
            index,
            RgbColor{static_cast<uint8_t>(chosen.red()),
                     static_cast<uint8_t>(chosen.green()),
                     static_cast<uint8_t>(chosen.blue())},
            QStringLiteral("Edit Palette Color #%1").arg(index));
    }
}

void PaletteWidget::updateInfoLabels() {
    if (!m_doc) {
        m_infoLabel->setText(QStringLiteral("-"));
        return;
    }
    const uint8_t p = m_doc->primaryColorIndex();
    const uint8_t s = m_doc->secondaryColorIndex();
    const QColor pc = m_doc->primaryColor();
    const QColor sc = m_doc->secondaryColor();
    const QString fgText = m_doc->hasCustomPrimaryColor()
        ? QStringLiteral("FG Custom (%1,%2,%3)").arg(pc.red()).arg(pc.green()).arg(pc.blue())
        : QStringLiteral("FG #%1 (%2,%3,%4)").arg(p).arg(pc.red()).arg(pc.green()).arg(pc.blue());
    const QString bgText = m_doc->hasCustomSecondaryColor()
        ? QStringLiteral("BG Custom (%1,%2,%3)").arg(sc.red()).arg(sc.green()).arg(sc.blue())
        : QStringLiteral("BG #%1 (%2,%3,%4)").arg(s).arg(sc.red()).arg(sc.green()).arg(sc.blue());
    m_infoLabel->setText(
        QStringLiteral("%1 | %2 | %3")
            .arg(fgText, bgText, trKey(QStringLiteral("palette.colors_count")).arg(m_doc->sprite().paletteCount)));
}

void PaletteWidget::retranslateUi() {
    m_loadBtn->setText(trKey(QStringLiteral("palette.load")));
    m_saveBtn->setText(trKey(QStringLiteral("palette.save")));
    m_genBtn->setText(trKey(QStringLiteral("palette.generate")));
    m_hoverLabel->setText(trKey(QStringLiteral("palette.hint")));
    updateInfoLabels();
}

} // namespace gss
