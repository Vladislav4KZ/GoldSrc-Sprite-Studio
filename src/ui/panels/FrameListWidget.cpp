#include "FrameListWidget.h"
#include "../widgets/IconHelper.h"
#include "../../core/sprite/SpriteRenderer.h"
#include "../../localization/TranslationManager.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QMenu>
#include <QPixmap>
#include <QVBoxLayout>

namespace gss {

FrameListWidget::FrameListWidget(QWidget* parent)
    : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(6);

    auto* bar = new QHBoxLayout();
    bar->setSpacing(4);
    m_addBtn = new QToolButton(this);
    m_dupBtn = new QToolButton(this);
    m_delBtn = new QToolButton(this);
    m_impBtn = new QToolButton(this);

    for (auto* b : {m_addBtn, m_dupBtn, m_delBtn, m_impBtn}) {
        b->setAutoRaise(true);
        b->setIconSize(QSize(16, 16));
        bar->addWidget(b);
    }
    bar->addStretch();
    root->addLayout(bar);

    m_list = new QListWidget(this);
    m_list->setIconSize(QSize(48, 48));
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    root->addWidget(m_list, 1);

    connect(m_addBtn, &QToolButton::clicked, this, [this]() {
        if (m_doc) m_doc->addEmptyFrame(m_doc->currentFrameIndex());
    });
    connect(m_dupBtn, &QToolButton::clicked, this, [this]() {
        if (m_doc) m_doc->duplicateFrame(m_doc->currentFrameIndex());
    });
    connect(m_delBtn, &QToolButton::clicked, this, [this]() {
        if (m_doc) m_doc->deleteFrames(m_doc->selectedFrames());
    });
    connect(m_impBtn, &QToolButton::clicked, this, &FrameListWidget::importFrameRequested);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updating || !m_doc || row < 0) return;
        m_doc->setCurrentFrameIndex(row);
    });

    connect(m_list, &QListWidget::itemSelectionChanged, this, [this]() {
        if (m_updating || !m_doc) return;
        QList<int> sel;
        for (QListWidgetItem* it : m_list->selectedItems()) {
            sel.append(m_list->row(it));
        }
        m_doc->setSelectedFrames(sel);
    });

    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex&, int start, int, const QModelIndex&, int destinationRow) {
        if (m_updating || !m_doc) return;
        const int target = (destinationRow > start) ? (destinationRow - 1) : destinationRow;
        m_doc->moveFrame(start, target);
    });

    connect(m_list, &QListWidget::customContextMenuRequested, this, &FrameListWidget::showContextMenu);

    retranslateUi();
}

void FrameListWidget::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) disconnect(m_doc, nullptr, this, nullptr);
    m_doc = doc;
    if (m_doc) {
        connect(m_doc, &SpriteDocument::frameListChanged, this, &FrameListWidget::rebuildList);
        connect(m_doc, &SpriteDocument::paletteChanged, this, &FrameListWidget::rebuildList);
        connect(m_doc, &SpriteDocument::framePixelsChanged, this, [this](int idx) {
            if (!m_doc || idx < 0 || idx >= m_list->count()) return;
            QImage thumb = m_doc->renderFrameThumbnail(idx, 48);
            if (!thumb.isNull()) {
                m_list->item(idx)->setIcon(QIcon(QPixmap::fromImage(thumb)));
            }
        });
        connect(m_doc, &SpriteDocument::currentFrameChanged, this, &FrameListWidget::syncSelection);
    }
    rebuildList();
}

void FrameListWidget::rebuildList() {
    m_updating = true;
    m_list->clear();

    if (m_doc) {
        const auto& sprite = m_doc->sprite();
        const int total = sprite.totalDisplayFrames();
        for (int i = 0; i < total; ++i) {
            int ei = 0, si = 0;
            sprite.locateFlatFrame(i, ei, si);
            const auto& entry = sprite.frames[ei];
            const auto& sub = entry.subFrames[si];

            QImage thumb = m_doc->renderFrameThumbnail(i, 48);
            QString text = QStringLiteral("%1  %2x%3")
                               .arg(i + 1)
                               .arg(sub.width)
                               .arg(sub.height);
            if (entry.isGroup()) {
                text += QStringLiteral("  [G%1.%2]").arg(ei + 1).arg(si + 1);
            }
            auto* item = new QListWidgetItem(QIcon(QPixmap::fromImage(thumb)), text);
            m_list->addItem(item);
        }
        syncSelection();
    }
    m_updating = false;
}

void FrameListWidget::syncSelection() {
    if (!m_doc) return;
    m_updating = true;
    const int cur = m_doc->currentFrameIndex();
    if (cur >= 0 && cur < m_list->count()) {
        m_list->setCurrentRow(cur);
    }
    m_updating = false;
}

void FrameListWidget::showContextMenu(const QPoint& pos) {
    if (!m_doc) return;
    QMenu menu(this);
    QAction* addAct = menu.addAction(trKey(QStringLiteral("frame.add")));
    QAction* dupAct = menu.addAction(trKey(QStringLiteral("frame.duplicate")));
    QAction* impAct = menu.addAction(trKey(QStringLiteral("frame.import")));
    menu.addSeparator();
    QAction* delAct = menu.addAction(trKey(QStringLiteral("frame.delete")));
    delAct->setEnabled(m_doc->frameCount() > 1);

    QAction* chosen = menu.exec(m_list->mapToGlobal(pos));
    if (chosen == addAct) m_doc->addEmptyFrame(m_doc->currentFrameIndex());
    else if (chosen == dupAct) m_doc->duplicateFrame(m_doc->currentFrameIndex());
    else if (chosen == impAct) emit importFrameRequested();
    else if (chosen == delAct) m_doc->deleteFrames(m_doc->selectedFrames());
}

void FrameListWidget::retranslateUi() {
    m_addBtn->setIcon(IconHelper::icon(QStringLiteral("add"), this));
    m_dupBtn->setIcon(IconHelper::icon(QStringLiteral("duplicate"), this));
    m_delBtn->setIcon(IconHelper::icon(QStringLiteral("delete"), this));
    m_impBtn->setIcon(IconHelper::icon(QStringLiteral("import"), this));

    m_addBtn->setToolTip(trKey(QStringLiteral("frame.add")));
    m_dupBtn->setToolTip(trKey(QStringLiteral("frame.duplicate")));
    m_delBtn->setToolTip(trKey(QStringLiteral("frame.delete")));
    m_impBtn->setToolTip(trKey(QStringLiteral("frame.import")));
}

} // namespace gss
