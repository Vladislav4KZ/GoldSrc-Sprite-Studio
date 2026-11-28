#pragma once

#include "../../core/document/SpriteDocument.h"

#include <QListWidget>
#include <QPointer>
#include <QToolButton>
#include <QWidget>

namespace gss {

class FrameListWidget : public QWidget {
    Q_OBJECT
public:
    explicit FrameListWidget(QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    void retranslateUi();

signals:
    void importFrameRequested();

private slots:
    void rebuildList();
    void syncSelection();
    void showContextMenu(const QPoint& pos);

private:
    QPointer<SpriteDocument> m_doc;
    QListWidget* m_list = nullptr;
    QToolButton* m_addBtn = nullptr;
    QToolButton* m_dupBtn = nullptr;
    QToolButton* m_delBtn = nullptr;
    QToolButton* m_impBtn = nullptr;
    bool m_updating = false;
};

} // namespace gss
