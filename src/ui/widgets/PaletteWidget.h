#pragma once

#include "../../core/document/SpriteDocument.h"

#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QWidget>

namespace gss {

class PaletteGridCanvas : public QWidget {
    Q_OBJECT
public:
    explicit PaletteGridCanvas(QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void colorHovered(int index);
    void colorDoubleClicked(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    int indexAtPos(const QPoint& pos) const;
    QPointer<SpriteDocument> m_doc;
    int m_hoverIndex = -1;
};

class PaletteWidget : public QWidget {
    Q_OBJECT
public:
    explicit PaletteWidget(QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    void retranslateUi();

signals:
    void loadPaletteRequested();
    void savePaletteRequested();
    void generatePaletteRequested();

private slots:
    void updateInfoLabels();
    void editColorAtIndex(int index);

private:
    QPointer<SpriteDocument> m_doc;
    PaletteGridCanvas* m_grid = nullptr;
    QLabel* m_infoLabel = nullptr;
    QLabel* m_hoverLabel = nullptr;
    QPushButton* m_loadBtn = nullptr;
    QPushButton* m_saveBtn = nullptr;
    QPushButton* m_genBtn = nullptr;
};

} // namespace gss
