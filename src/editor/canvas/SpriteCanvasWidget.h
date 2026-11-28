#pragma once

#include "../tools/ToolTypes.h"
#include "../../core/document/SpriteDocument.h"

#include <QColor>
#include <QImage>
#include <QPointer>
#include <QScrollBar>
#include <QWidget>
#include <optional>
#include <vector>

namespace gss {

class SpriteCanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit SpriteCanvasWidget(QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    SpriteDocument* document() const { return m_doc; }

    EditorTool activeTool() const { return m_tool; }
    void setActiveTool(EditorTool tool);

    int brushSize() const { return m_brushSize; }
    void setBrushSize(int size);

    double zoomFactor() const { return m_zoom; }
    void setZoomFactor(double zoom, const QPointF& anchorViewport = QPointF(-1, -1));
    void zoomIn();
    void zoomOut();
    void zoomReset();
    void fitToWindow();

    QScrollBar* horizontalScrollBar() const { return m_hScroll; }
    QScrollBar* verticalScrollBar() const { return m_vScroll; }
    QPointF panOffset() const { return m_panOffset; }

    bool showPixelGrid() const { return m_showPixelGrid; }
    void setShowPixelGrid(bool show);

    bool showImageBounds() const { return m_showImageBounds; }
    void setShowImageBounds(bool show);

    bool showOriginCrosshair() const { return m_showOriginCrosshair; }
    void setShowOriginCrosshair(bool show);

    CanvasBackgroundMode backgroundMode() const { return m_bgMode; }
    void setBackgroundMode(CanvasBackgroundMode mode);

    QColor customBackgroundColor() const { return m_customBg; }
    void setCustomBackgroundColor(const QColor& color);

    int checkerboardSize() const { return m_checkerSize; }
    void setCheckerboardSize(int size);

    void refreshCanvas();

signals:
    void zoomChanged(double zoom);
    void hoverPixelChanged(int x, int y, bool inside, int paletteIndex);
    void statusMessageRequested(const QString& msg);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    int viewportWidth() const;
    int viewportHeight() const;
    void updateScrollBars();
    QPointF imageTopLeftInViewport() const;
    QPoint viewportToImagePixel(const QPointF& pos, bool* inside = nullptr) const;
    QRectF imageRectInViewport() const;
    void rebuildCachedImage();
    void resolveActiveDrawColor(Qt::MouseButton button,
                                bool isEraser,
                                uint8_t& outIndex,
                                std::optional<QColor>& outCustomRgb) const;
    void applyToolPreviewToWorkingCopy(const QPoint& currentPixel);
    void commitWorkingStroke(const QString& actionName);
    void updateCursorForTool();

    QPointer<SpriteDocument> m_doc;
    QImage m_cachedImage;
    bool m_cacheDirty = true;

    QScrollBar* m_hScroll = nullptr;
    QScrollBar* m_vScroll = nullptr;
    bool m_updatingScrollBars = false;

    EditorTool m_tool = EditorTool::Pencil;
    int m_brushSize = 1;

    double m_zoom = 8.0;
    QPointF m_panOffset = QPointF(0.0, 0.0);
    bool m_hasFittedInitial = false;

    bool m_showPixelGrid = true;
    bool m_showImageBounds = true;
    bool m_showOriginCrosshair = true;
    CanvasBackgroundMode m_bgMode = CanvasBackgroundMode::Checkerboard;
    QColor m_customBg = QColor(42, 46, 54);
    int m_checkerSize = 8;

    // Interaction state
    bool m_spaceHeld = false;
    bool m_panning = false;
    QPointF m_panStartMouse;
    QPointF m_panStartOffset;

    bool m_drawing = false;
    Qt::MouseButton m_activeButton = Qt::LeftButton;
    QPoint m_startPixel;
    QPoint m_lastPixel;
    QPoint m_hoverPixel = QPoint(-1, -1);
    bool m_hoverInside = false;

    std::vector<uint8_t> m_strokeOriginalPixels;
    std::vector<uint8_t> m_strokeWorkingPixels;
    QImage m_strokeOriginalOverlay;
    QImage m_strokeWorkingOverlay;
    QRect m_pendingRect;
};

} // namespace gss
