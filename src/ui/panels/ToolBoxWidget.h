#pragma once

#include "../../core/document/SpriteDocument.h"
#include "../../editor/tools/ToolTypes.h"

#include <QButtonGroup>
#include <QLabel>
#include <QPointer>
#include <QSpinBox>
#include <QToolButton>
#include <QWidget>

namespace gss {

class ToolBoxWidget : public QWidget {
    Q_OBJECT
public:
    explicit ToolBoxWidget(QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    void setActiveTool(EditorTool tool);
    void setBrushSize(int size);
    void retranslateUi();

signals:
    void toolSelected(EditorTool tool);
    void brushSizeChanged(int size);

private slots:
    void updateColorSwatches();

private:
    QPointer<SpriteDocument> m_doc;
    QButtonGroup* m_toolGroup = nullptr;
    struct ToolBtn {
        EditorTool tool;
        QString iconName;
        QString labelKey;
        QToolButton* button = nullptr;
    };
    std::vector<ToolBtn> m_buttons;

    QLabel* m_brushLabel = nullptr;
    QSpinBox* m_brushSpin = nullptr;
    QToolButton* m_fgSwatch = nullptr;
    QToolButton* m_bgSwatch = nullptr;
    QToolButton* m_swapBtn = nullptr;
};

} // namespace gss
