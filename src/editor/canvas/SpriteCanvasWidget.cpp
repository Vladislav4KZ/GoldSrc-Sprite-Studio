#include "SpriteCanvasWidget.h"
#include "../tools/DrawingTools.h"
#include "../../core/sprite/SpriteRenderer.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace gss {

SpriteCanvasWidget::SpriteCanvasWidget(QWidget* parent)
    : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAutoFillBackground(false);

    m_hScroll = new QScrollBar(Qt::Horizontal, this);
    m_vScroll = new QScrollBar(Qt::Vertical, this);
    m_hScroll->setCursor(Qt::ArrowCursor);
    m_vScroll->setCursor(Qt::ArrowCursor);
    m_hScroll->hide();
    m_vScroll->hide();

    connect(m_hScroll, &QScrollBar::valueChanged, this, [this](int val) {
        if (m_updatingScrollBars || !m_doc || !m_doc->currentFrame()) return;
        const SpriteSubFrame* sub = m_doc->currentFrame();
        const double halfPanX = std::max(1.0, (sub->width * m_zoom - viewportWidth()) * 0.5 + 24.0);
        m_panOffset.setX(std::clamp(halfPanX - static_cast<double>(val), -halfPanX, halfPanX));
        update();
    });

    connect(m_vScroll, &QScrollBar::valueChanged, this, [this](int val) {
        if (m_updatingScrollBars || !m_doc || !m_doc->currentFrame()) return;
        const SpriteSubFrame* sub = m_doc->currentFrame();
        const double halfPanY = std::max(1.0, (sub->height * m_zoom - viewportHeight()) * 0.5 + 24.0);
        m_panOffset.setY(std::clamp(halfPanY - static_cast<double>(val), -halfPanY, halfPanY));
        update();
    });

    updateCursorForTool();
}

void SpriteCanvasWidget::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) {
        disconnect(m_doc, nullptr, this, nullptr);
    }
    m_doc = doc;
    m_cacheDirty = true;
    m_drawing = false;
    m_pendingRect = QRect();
    m_strokeOriginalOverlay = QImage();
    m_strokeWorkingOverlay = QImage();
    m_hasFittedInitial = false;

    if (m_doc) {
        connect(m_doc, &SpriteDocument::currentFrameChanged, this, [this](int) {
            m_cacheDirty = true;
            updateScrollBars();
            update();
        });
        connect(m_doc, &SpriteDocument::framePixelsChanged, this, [this](int) {
            m_cacheDirty = true;
            update();
        });
        connect(m_doc, &SpriteDocument::frameListChanged, this, [this]() {
            m_cacheDirty = true;
            updateScrollBars();
            update();
        });
        connect(m_doc, &SpriteDocument::paletteChanged, this, [this]() {
            m_cacheDirty = true;
            update();
        });
        connect(m_doc, &SpriteDocument::metadataChanged, this, [this]() {
            m_cacheDirty = true;
            updateScrollBars();
            update();
        });
        connect(m_doc, &SpriteDocument::selectionChanged, this, [this](const QRect&) {
            update();
        });
        fitToWindow();
    } else {
        updateScrollBars();
    }
    update();
}

void SpriteCanvasWidget::setActiveTool(EditorTool tool) {
    if (m_tool != tool) {
        m_tool = tool;
        m_pendingRect = QRect();
        updateCursorForTool();
        update();
    }
}

void SpriteCanvasWidget::setBrushSize(int size) {
    m_brushSize = std::clamp(size, 1, 32);
    update();
}

int SpriteCanvasWidget::viewportWidth() const {
    const int sbW = (m_vScroll && m_vScroll->isVisible()) ? m_vScroll->width() : 0;
    return std::max(1, width() - sbW);
}

int SpriteCanvasWidget::viewportHeight() const {
    const int sbH = (m_hScroll && m_hScroll->isVisible()) ? m_hScroll->height() : 0;
    return std::max(1, height() - sbH);
}

void SpriteCanvasWidget::updateScrollBars() {
    if (!m_hScroll || !m_vScroll) return;

    const SpriteSubFrame* sub = m_doc ? m_doc->currentFrame() : nullptr;
    const int sbExtent = std::max(14, style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this));

    bool needH = false;
    bool needV = false;
    if (sub && width() > 0 && height() > 0) {
        const double imgW = sub->width * m_zoom;
        const double imgH = sub->height * m_zoom;
        needH = imgW > static_cast<double>(width());
        needV = imgH > static_cast<double>(height());
        if (needH && !needV && imgH > static_cast<double>(height() - sbExtent)) {
            needV = true;
        }
        if (needV && !needH && imgW > static_cast<double>(width() - sbExtent)) {
            needH = true;
        }
    }

    const int vpW = std::max(1, width() - (needV ? sbExtent : 0));
    const int vpH = std::max(1, height() - (needH ? sbExtent : 0));

    m_updatingScrollBars = true;
    m_hScroll->setVisible(needH);
    m_vScroll->setVisible(needV);
    if (needH) {
        m_hScroll->setGeometry(0, vpH, vpW, sbExtent);
    }
    if (needV) {
        m_vScroll->setGeometry(vpW, 0, sbExtent, vpH);
    }

    constexpr double margin = 24.0;
    if (sub && needH) {
        const double halfPanX = std::max(1.0, (sub->width * m_zoom - vpW) * 0.5 + margin);
        m_panOffset.setX(std::clamp(m_panOffset.x(), -halfPanX, halfPanX));
        const int rangeX = static_cast<int>(std::ceil(2.0 * halfPanX));
        m_hScroll->setRange(0, rangeX);
        m_hScroll->setPageStep(vpW);
        m_hScroll->setSingleStep(std::max(8, static_cast<int>(std::round(m_zoom))));
        m_hScroll->setValue(std::clamp(static_cast<int>(std::lround(halfPanX - m_panOffset.x())), 0, rangeX));
    } else {
        m_panOffset.setX(0.0);
        m_hScroll->setRange(0, 0);
    }

    if (sub && needV) {
        const double halfPanY = std::max(1.0, (sub->height * m_zoom - vpH) * 0.5 + margin);
        m_panOffset.setY(std::clamp(m_panOffset.y(), -halfPanY, halfPanY));
        const int rangeY = static_cast<int>(std::ceil(2.0 * halfPanY));
        m_vScroll->setRange(0, rangeY);
        m_vScroll->setPageStep(vpH);
        m_vScroll->setSingleStep(std::max(8, static_cast<int>(std::round(m_zoom))));
        m_vScroll->setValue(std::clamp(static_cast<int>(std::lround(halfPanY - m_panOffset.y())), 0, rangeY));
    } else {
        m_panOffset.setY(0.0);
        m_vScroll->setRange(0, 0);
    }
    m_updatingScrollBars = false;
}

void SpriteCanvasWidget::setZoomFactor(double zoom, const QPointF& anchorViewport) {
    const double clamped = std::clamp(zoom, 0.25, 64.0);
    if (qFuzzyCompare(m_zoom, clamped)) return;

    const QPointF anchor = (anchorViewport.x() >= 0.0)
        ? anchorViewport
        : QPointF(viewportWidth() * 0.5, viewportHeight() * 0.5);

    const QPointF oldTopLeft = imageTopLeftInViewport();
    const QPointF imgCoord = (anchor - oldTopLeft) / m_zoom;

    m_zoom = clamped;
    updateScrollBars();

    const QPointF centerBase(viewportWidth() * 0.5, viewportHeight() * 0.5);
    const SpriteSubFrame* sub = m_doc ? m_doc->currentFrame() : nullptr;
    if (sub) {
        const QPointF newCenteredTopLeft = centerBase - QPointF(sub->width * m_zoom * 0.5, sub->height * m_zoom * 0.5);
        const QPointF desiredTopLeft = anchor - imgCoord * m_zoom;
        m_panOffset = desiredTopLeft - newCenteredTopLeft;
    }

    updateScrollBars();
    emit zoomChanged(m_zoom);
    update();
}

void SpriteCanvasWidget::zoomIn() {
    setZoomFactor(m_zoom * 1.25);
}

void SpriteCanvasWidget::zoomOut() {
    setZoomFactor(m_zoom / 1.25);
}

void SpriteCanvasWidget::zoomReset() {
    m_panOffset = QPointF(0.0, 0.0);
    setZoomFactor(1.0);
}

void SpriteCanvasWidget::fitToWindow() {
    if (!m_doc || !m_doc->currentFrame()) return;
    if (!isVisible() || width() < 120 || height() < 120) {
        m_hasFittedInitial = false;
        return;
    }
    const SpriteSubFrame* sub = m_doc->currentFrame();
    const double availW = std::max(32.0, static_cast<double>(width()) - 48.0);
    const double availH = std::max(32.0, static_cast<double>(height()) - 48.0);
    double scale = std::min(availW / sub->width, availH / sub->height);
    if (scale >= 2.0) {
        scale = std::floor(scale);
    }
    m_panOffset = QPointF(0.0, 0.0);
    m_zoom = std::clamp(scale, 0.25, 32.0);
    m_hasFittedInitial = true;
    updateScrollBars();
    emit zoomChanged(m_zoom);
    update();
}

void SpriteCanvasWidget::setShowPixelGrid(bool show) {
    if (m_showPixelGrid != show) {
        m_showPixelGrid = show;
        update();
    }
}

void SpriteCanvasWidget::setShowImageBounds(bool show) {
    if (m_showImageBounds != show) {
        m_showImageBounds = show;
        update();
    }
}

void SpriteCanvasWidget::setShowOriginCrosshair(bool show) {
    if (m_showOriginCrosshair != show) {
        m_showOriginCrosshair = show;
        update();
    }
}

void SpriteCanvasWidget::setBackgroundMode(CanvasBackgroundMode mode) {
    if (m_bgMode != mode) {
        m_bgMode = mode;
        m_cacheDirty = true;
        update();
    }
}

void SpriteCanvasWidget::setCustomBackgroundColor(const QColor& color) {
    if (color.isValid()) {
        m_customBg = color;
        m_cacheDirty = true;
        update();
    }
}

void SpriteCanvasWidget::setCheckerboardSize(int size) {
    m_checkerSize = std::clamp(size, 4, 32);
    update();
}

void SpriteCanvasWidget::refreshCanvas() {
    m_cacheDirty = true;
    update();
}

QPointF SpriteCanvasWidget::imageTopLeftInViewport() const {
    const SpriteSubFrame* sub = m_doc ? m_doc->currentFrame() : nullptr;
    if (!sub) return QPointF(0, 0);
    const QPointF center(viewportWidth() * 0.5, viewportHeight() * 0.5);
    return center - QPointF(sub->width * m_zoom * 0.5, sub->height * m_zoom * 0.5) + m_panOffset;
}

QRectF SpriteCanvasWidget::imageRectInViewport() const {
    const SpriteSubFrame* sub = m_doc ? m_doc->currentFrame() : nullptr;
    if (!sub) return QRectF();
    const QPointF tl = imageTopLeftInViewport();
    return QRectF(tl.x(), tl.y(), sub->width * m_zoom, sub->height * m_zoom);
}

QPoint SpriteCanvasWidget::viewportToImagePixel(const QPointF& pos, bool* inside) const {
    const SpriteSubFrame* sub = m_doc ? m_doc->currentFrame() : nullptr;
    if (!sub) {
        if (inside) *inside = false;
        return QPoint(-1, -1);
    }
    const QPointF tl = imageTopLeftInViewport();
    const int px = static_cast<int>(std::floor((pos.x() - tl.x()) / m_zoom));
    const int py = static_cast<int>(std::floor((pos.y() - tl.y()) / m_zoom));
    const bool in = (px >= 0 && py >= 0 && px < sub->width && py < sub->height);
    if (inside) *inside = in;
    return QPoint(px, py);
}

void SpriteCanvasWidget::rebuildCachedImage() {
    m_cacheDirty = false;
    if (!m_doc || !m_doc->currentFrame()) {
        m_cachedImage = QImage();
        return;
    }

    const int curIdx = m_doc->currentFrameIndex();
    const SpriteSubFrame* sub = m_doc->currentFrame();
    SpriteSubFrame previewFrame = *sub;
    QImage overlay = m_doc->customOverlayAt(curIdx);

    if (m_drawing && !m_strokeWorkingPixels.empty() &&
        m_strokeWorkingPixels.size() == previewFrame.pixels.size()) {
        previewFrame.pixels = m_strokeWorkingPixels;
        overlay = m_strokeWorkingOverlay;
    }

    if (m_doc->sprite().texFormat == SpriteTexFormat::Additive &&
        m_bgMode != CanvasBackgroundMode::Checkerboard) {
        QColor bg = m_customBg;
        if (m_bgMode == CanvasBackgroundMode::Dark) bg = QColor(24, 26, 30);
        else if (m_bgMode == CanvasBackgroundMode::Light) bg = QColor(232, 234, 238);
        m_cachedImage = SpriteDocument::renderCompositeOnBackground(previewFrame, m_doc->sprite(), overlay, bg);
    } else {
        m_cachedImage = SpriteDocument::renderCompositeRgba(previewFrame, m_doc->sprite(), overlay, true);
    }
}

void SpriteCanvasWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    const int vpW = viewportWidth();
    const int vpH = viewportHeight();
    const QRect vpRect(0, 0, vpW, vpH);

    // Paint bottom-right scrollbar intersection corner if both scrollbars are visible
    if (m_hScroll->isVisible() && m_vScroll->isVisible()) {
        p.fillRect(QRect(vpW, vpH, width() - vpW, height() - vpH), palette().color(QPalette::Window));
    }

    p.save();
    p.setClipRect(vpRect);

    // Viewport backdrop slightly recessed compared to panels
    p.fillRect(vpRect, palette().color(QPalette::Dark).darker(125));

    if (!m_doc || !m_doc->currentFrame()) {
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(vpRect, Qt::AlignCenter, QStringLiteral("No sprite loaded"));
        p.restore();
        return;
    }

    if (m_cacheDirty) {
        rebuildCachedImage();
    }

    const SpriteSubFrame* sub = m_doc->currentFrame();
    const QRectF imgRect = imageRectInViewport();

    // Draw background inside sprite bounds
    p.save();
    p.setClipRect(imgRect.intersected(QRectF(vpRect)));
    if (m_bgMode == CanvasBackgroundMode::Checkerboard) {
        const int cs = m_checkerSize;
        const QColor c1(170, 174, 182);
        const QColor c2(210, 214, 222);
        const int x0 = static_cast<int>(std::floor(imgRect.left()));
        const int y0 = static_cast<int>(std::floor(imgRect.top()));
        const int x1 = static_cast<int>(std::ceil(imgRect.right()));
        const int y1 = static_cast<int>(std::ceil(imgRect.bottom()));
        for (int y = y0; y < y1; y += cs) {
            for (int x = x0; x < x1; x += cs) {
                const bool alt = (((x - x0) / cs) + ((y - y0) / cs)) & 1;
                p.fillRect(x, y, cs, cs, alt ? c1 : c2);
            }
        }
    } else {
        QColor bg = m_customBg;
        if (m_bgMode == CanvasBackgroundMode::Dark) bg = QColor(24, 26, 30);
        else if (m_bgMode == CanvasBackgroundMode::Light) bg = QColor(232, 234, 238);
        p.fillRect(imgRect, bg);
    }

    // Nearest-neighbor pixel-perfect sprite rendering
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(imgRect, m_cachedImage);
    p.restore();

    // Pixel grid (shown when zoom >= 4.0 and enabled)
    if (m_showPixelGrid && m_zoom >= 4.0) {
        p.save();
        p.setPen(QPen(QColor(128, 128, 128, 70), 1.0));
        for (int x = 1; x < sub->width; ++x) {
            const double vx = imgRect.left() + x * m_zoom;
            p.drawLine(QPointF(vx, imgRect.top()), QPointF(vx, imgRect.bottom()));
        }
        for (int y = 1; y < sub->height; ++y) {
            const double vy = imgRect.top() + y * m_zoom;
            p.drawLine(QPointF(imgRect.left(), vy), QPointF(imgRect.right(), vy));
        }
        p.restore();
    }

    // Image bounds outline
    if (m_showImageBounds) {
        p.save();
        p.setPen(QPen(QColor(255, 255, 255, 160), 1.0));
        p.drawRect(imgRect.adjusted(-0.5, -0.5, 0.5, 0.5));
        p.restore();
    }

    // Origin crosshair
    if (m_showOriginCrosshair) {
        const double ox = imgRect.left() + static_cast<double>(-sub->originX) * m_zoom;
        const double oy = imgRect.top() + static_cast<double>(sub->originY) * m_zoom;
        p.save();
        p.setPen(QPen(QColor(235, 130, 40, 210), 1.0, Qt::DashLine));
        p.drawLine(QPointF(ox, imgRect.top() - 12.0), QPointF(ox, imgRect.bottom() + 12.0));
        p.drawLine(QPointF(imgRect.left() - 12.0, oy), QPointF(imgRect.right() + 12.0, oy));
        p.setPen(QPen(QColor(255, 190, 90), 1.5));
        p.drawEllipse(QPointF(ox, oy), 4.0, 4.0);
        p.restore();
    }

    // Active selection marquee
    const QRect sel = m_doc->selectionRect();
    if (!sel.isNull()) {
        const QRectF sr(imgRect.left() + sel.x() * m_zoom,
                        imgRect.top() + sel.y() * m_zoom,
                        sel.width() * m_zoom,
                        sel.height() * m_zoom);
        p.save();
        p.setPen(QPen(Qt::black, 1.0));
        p.drawRect(sr);
        p.setPen(QPen(Qt::white, 1.0, Qt::DashLine));
        p.drawRect(sr);
        p.restore();
    }

    // Pending Selection or Crop drag rectangle
    if (m_drawing && (m_tool == EditorTool::Selection || m_tool == EditorTool::Crop) && !m_pendingRect.isNull()) {
        const QRect nr = m_pendingRect.normalized();
        const QRectF vr(imgRect.left() + nr.x() * m_zoom,
                        imgRect.top() + nr.y() * m_zoom,
                        nr.width() * m_zoom,
                        nr.height() * m_zoom);
        p.save();
        p.setPen(QPen(m_tool == EditorTool::Crop ? QColor(240, 160, 40) : QColor(80, 165, 255), 1.5, Qt::DashLine));
        p.fillRect(vr, m_tool == EditorTool::Crop ? QColor(240, 160, 40, 40) : QColor(80, 165, 255, 35));
        p.drawRect(vr);
        p.restore();
    }

    // Hover brush footprint preview
    if (m_hoverInside && !m_panning && !m_spaceHeld &&
        (m_tool == EditorTool::Pencil || m_tool == EditorTool::Eraser)) {
        const int half = m_brushSize / 2;
        const QRectF br(imgRect.left() + (m_hoverPixel.x() - half) * m_zoom,
                        imgRect.top() + (m_hoverPixel.y() - half) * m_zoom,
                        m_brushSize * m_zoom,
                        m_brushSize * m_zoom);
        p.save();
        p.setPen(QPen(QColor(255, 255, 255, 200), 1.0));
        p.drawRect(br.adjusted(0.5, 0.5, -0.5, -0.5));
        p.restore();
    }

    p.restore();
}

void SpriteCanvasWidget::resolveActiveDrawColor(Qt::MouseButton button,
                                                bool isEraser,
                                                uint8_t& outIndex,
                                                std::optional<QColor>& outCustomRgb) const {
    outCustomRgb.reset();
    if (!m_doc) {
        outIndex = 0;
        return;
    }

    if (isEraser) {
        if (m_doc->sprite().texFormat == SpriteTexFormat::AlphaTest) {
            outIndex = 255;
            return;
        }
        outIndex = m_doc->secondaryColorIndex();
        if (m_doc->hasCustomSecondaryColor()) {
            outCustomRgb = m_doc->secondaryColor();
        }
        return;
    }

    if (button == Qt::RightButton) {
        outIndex = m_doc->secondaryColorIndex();
        if (m_doc->hasCustomSecondaryColor()) {
            outCustomRgb = m_doc->secondaryColor();
        }
    } else {
        outIndex = m_doc->primaryColorIndex();
        if (m_doc->hasCustomPrimaryColor()) {
            outCustomRgb = m_doc->primaryColor();
        }
    }
}

void SpriteCanvasWidget::mousePressEvent(QMouseEvent* event) {
    setFocus();
    if (!m_doc || !m_doc->currentFrame()) return;

    if (event->button() == Qt::MiddleButton || (m_spaceHeld && event->button() == Qt::LeftButton)) {
        m_panning = true;
        m_panStartMouse = event->position();
        m_panStartOffset = m_panOffset;
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) {
        return;
    }

    bool inside = false;
    const QPoint px = viewportToImagePixel(event->position(), &inside);
    const SpriteSubFrame* sub = m_doc->currentFrame();
    m_activeButton = event->button();
    m_startPixel = px;
    m_lastPixel = px;

    if (m_tool == EditorTool::Eyedropper) {
        if (inside) {
            const int curIdx = m_doc->currentFrameIndex();
            const QImage ov = m_doc->customOverlayAt(curIdx);
            const bool fromOverlay = (!ov.isNull() && ov.width() == sub->width && ov.height() == sub->height &&
                                      ov.pixelColor(px.x(), px.y()).alpha() > 0);
            if (fromOverlay) {
                const QColor picked = m_doc->pixelDisplayColor(curIdx, px.x(), px.y());
                if (m_activeButton == Qt::RightButton) {
                    m_doc->setSecondaryColor(picked);
                } else {
                    m_doc->setPrimaryColor(picked);
                }
            } else {
                const uint8_t idx = sub->pixelAt(px.x(), px.y());
                if (m_activeButton == Qt::RightButton) {
                    m_doc->setSecondaryColorIndex(idx);
                } else {
                    m_doc->setPrimaryColorIndex(idx);
                }
            }
        }
        return;
    }

    if (m_tool == EditorTool::PaintBucket) {
        if (inside) {
            const int curIdx = m_doc->currentFrameIndex();
            std::vector<uint8_t> oldPx = sub->pixels;
            std::vector<uint8_t> newPx = sub->pixels;
            QImage oldOv = m_doc->customOverlayAt(curIdx);
            QImage newOv = oldOv;
            uint8_t fillIdx = 0;
            std::optional<QColor> customFill;
            resolveActiveDrawColor(event->button(), false, fillIdx, customFill);
            DrawingTools::floodFillWithOverlay(newPx, newOv, sub->width, sub->height, px, fillIdx, customFill);
            m_doc->commitFramePixels(curIdx, std::move(oldPx), std::move(newPx),
                                     std::move(oldOv), std::move(newOv),
                                     QStringLiteral("Paint Bucket Fill"));
        }
        return;
    }

    m_drawing = true;
    const int curIdx = m_doc->currentFrameIndex();
    m_strokeOriginalPixels = sub->pixels;
    m_strokeWorkingPixels = sub->pixels;
    m_strokeOriginalOverlay = m_doc->customOverlayAt(curIdx);
    m_strokeWorkingOverlay = m_strokeOriginalOverlay;

    if (m_tool == EditorTool::Selection || m_tool == EditorTool::Crop) {
        const QPoint clamped(std::clamp(px.x(), 0, sub->width - 1),
                             std::clamp(px.y(), 0, sub->height - 1));
        m_startPixel = clamped;
        m_pendingRect = QRect(clamped, QSize(1, 1));
        update();
        return;
    }

    if (m_tool == EditorTool::Pencil || m_tool == EditorTool::Eraser) {
        uint8_t colorIdx = 0;
        std::optional<QColor> customRgb;
        resolveActiveDrawColor(m_activeButton, m_tool == EditorTool::Eraser, colorIdx, customRgb);
        DrawingTools::drawBrushStampWithOverlay(m_strokeWorkingPixels, m_strokeWorkingOverlay,
                                                sub->width, sub->height,
                                                px.x(), px.y(), m_brushSize, colorIdx, customRgb);
        m_cacheDirty = true;
        update();
    } else if (m_tool == EditorTool::Line || m_tool == EditorTool::Rectangle ||
               m_tool == EditorTool::FilledRectangle) {
        applyToolPreviewToWorkingCopy(px);
        m_cacheDirty = true;
        update();
    }
}

void SpriteCanvasWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_panning) {
        m_panOffset = m_panStartOffset + (event->position() - m_panStartMouse);
        updateScrollBars();
        update();
        return;
    }

    if (!m_doc || !m_doc->currentFrame()) return;
    const SpriteSubFrame* sub = m_doc->currentFrame();

    bool inside = false;
    const QPoint px = viewportToImagePixel(event->position(), &inside);
    m_hoverPixel = px;
    m_hoverInside = inside;
    const int palIdx = inside ? static_cast<int>(sub->pixelAt(px.x(), px.y())) : -1;
    emit hoverPixelChanged(px.x(), px.y(), inside, palIdx);

    if (!m_drawing) {
        update();
        return;
    }

    if (m_tool == EditorTool::Selection || m_tool == EditorTool::Crop) {
        const QPoint clamped(std::clamp(px.x(), 0, sub->width - 1),
                             std::clamp(px.y(), 0, sub->height - 1));
        m_pendingRect = QRect(m_startPixel, clamped).normalized();
        update();
        return;
    }

    if (m_tool == EditorTool::Pencil || m_tool == EditorTool::Eraser) {
        uint8_t colorIdx = 0;
        std::optional<QColor> customRgb;
        resolveActiveDrawColor(m_activeButton, m_tool == EditorTool::Eraser, colorIdx, customRgb);
        DrawingTools::drawLineWithOverlay(m_strokeWorkingPixels, m_strokeWorkingOverlay,
                                          sub->width, sub->height,
                                          m_lastPixel, px, m_brushSize, colorIdx, customRgb);
        m_lastPixel = px;
        m_cacheDirty = true;
        update();
    } else if (m_tool == EditorTool::Line || m_tool == EditorTool::Rectangle ||
               m_tool == EditorTool::FilledRectangle || m_tool == EditorTool::Move) {
        applyToolPreviewToWorkingCopy(px);
        m_cacheDirty = true;
        update();
    }
}

void SpriteCanvasWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (m_panning && (event->button() == Qt::MiddleButton || event->button() == Qt::LeftButton)) {
        m_panning = false;
        updateCursorForTool();
        return;
    }

    if (!m_drawing || !m_doc || !m_doc->currentFrame()) {
        m_drawing = false;
        return;
    }

    m_drawing = false;

    if (m_tool == EditorTool::Selection) {
        if (m_pendingRect.width() <= 1 && m_pendingRect.height() <= 1 && m_startPixel == m_lastPixel) {
            m_doc->clearSelection();
        } else {
            m_doc->setSelectionRect(m_pendingRect.normalized());
        }
        m_pendingRect = QRect();
        update();
        return;
    }

    if (m_tool == EditorTool::Crop) {
        const QRect cropRect = m_pendingRect.normalized();
        m_pendingRect = QRect();
        if (cropRect.width() >= 1 && cropRect.height() >= 1) {
            m_doc->cropFrameToRect(m_doc->currentFrameIndex(), cropRect);
        }
        updateScrollBars();
        update();
        return;
    }

    QString actionName = QStringLiteral("Edit Pixels");
    switch (m_tool) {
        case EditorTool::Pencil:          actionName = QStringLiteral("Pencil Stroke"); break;
        case EditorTool::Eraser:          actionName = QStringLiteral("Eraser Stroke"); break;
        case EditorTool::Line:            actionName = QStringLiteral("Draw Line"); break;
        case EditorTool::Rectangle:       actionName = QStringLiteral("Draw Rectangle"); break;
        case EditorTool::FilledRectangle: actionName = QStringLiteral("Draw Filled Rectangle"); break;
        case EditorTool::Move:            actionName = QStringLiteral("Move Pixels"); break;
        default: break;
    }
    commitWorkingStroke(actionName);
}

void SpriteCanvasWidget::applyToolPreviewToWorkingCopy(const QPoint& currentPixel) {
    const SpriteSubFrame* sub = m_doc ? m_doc->currentFrame() : nullptr;
    if (!sub) return;

    m_strokeWorkingPixels = m_strokeOriginalPixels;
    m_strokeWorkingOverlay = m_strokeOriginalOverlay;

    uint8_t colorIdx = 0;
    std::optional<QColor> customRgb;
    resolveActiveDrawColor(m_activeButton, false, colorIdx, customRgb);

    switch (m_tool) {
        case EditorTool::Line:
            DrawingTools::drawLineWithOverlay(m_strokeWorkingPixels, m_strokeWorkingOverlay,
                                              sub->width, sub->height,
                                              m_startPixel, currentPixel, m_brushSize, colorIdx, customRgb);
            break;
        case EditorTool::Rectangle:
            DrawingTools::drawRectangleWithOverlay(m_strokeWorkingPixels, m_strokeWorkingOverlay,
                                                   sub->width, sub->height,
                                                   QRect(m_startPixel, currentPixel), m_brushSize, colorIdx, customRgb, false);
            break;
        case EditorTool::FilledRectangle:
            DrawingTools::drawRectangleWithOverlay(m_strokeWorkingPixels, m_strokeWorkingOverlay,
                                                   sub->width, sub->height,
                                                   QRect(m_startPixel, currentPixel), m_brushSize, colorIdx, customRgb, true);
            break;
        case EditorTool::Move: {
            const QPoint delta = currentPixel - m_startPixel;
            uint8_t fillIdx = 0;
            std::optional<QColor> customFill;
            resolveActiveDrawColor(Qt::RightButton, true, fillIdx, customFill);
            DrawingTools::shiftPixelsWithOverlay(m_strokeWorkingPixels, m_strokeWorkingOverlay,
                                                 sub->width, sub->height,
                                                 delta.x(), delta.y(), fillIdx, customFill, m_doc->selectionRect());
            break;
        }
        default:
            break;
    }
}

void SpriteCanvasWidget::commitWorkingStroke(const QString& actionName) {
    if (!m_doc) return;
    if (m_strokeOriginalPixels != m_strokeWorkingPixels ||
        m_strokeOriginalOverlay != m_strokeWorkingOverlay) {
        m_doc->commitFramePixels(m_doc->currentFrameIndex(),
                                 std::move(m_strokeOriginalPixels),
                                 std::move(m_strokeWorkingPixels),
                                 std::move(m_strokeOriginalOverlay),
                                 std::move(m_strokeWorkingOverlay),
                                 actionName);
    }
    m_strokeOriginalPixels.clear();
    m_strokeWorkingPixels.clear();
    m_strokeOriginalOverlay = QImage();
    m_strokeWorkingOverlay = QImage();
    m_cacheDirty = true;
    update();
}

void SpriteCanvasWidget::wheelEvent(QWheelEvent* event) {
    const int deltaX = event->angleDelta().x();
    const int deltaY = event->angleDelta().y();

    if ((event->modifiers() & Qt::ShiftModifier) && deltaY != 0 && m_hScroll->isVisible()) {
        m_hScroll->setValue(m_hScroll->value() - deltaY / 2);
        event->accept();
        return;
    }
    if (deltaX != 0 && deltaY == 0 && m_hScroll->isVisible()) {
        m_hScroll->setValue(m_hScroll->value() - deltaX / 2);
        event->accept();
        return;
    }
    if (deltaY == 0) {
        event->ignore();
        return;
    }
    const double factor = (deltaY > 0) ? 1.15 : (1.0 / 1.15);
    setZoomFactor(m_zoom * factor, event->position());
    event->accept();
}

void SpriteCanvasWidget::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spaceHeld = true;
        if (!m_panning) setCursor(Qt::OpenHandCursor);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void SpriteCanvasWidget::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spaceHeld = false;
        if (!m_panning) updateCursorForTool();
        event->accept();
        return;
    }
    QWidget::keyReleaseEvent(event);
}

void SpriteCanvasWidget::leaveEvent(QEvent*) {
    m_hoverInside = false;
    emit hoverPixelChanged(-1, -1, false, -1);
    update();
}

void SpriteCanvasWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (!m_hasFittedInitial && m_doc && m_doc->currentFrame()) {
        fitToWindow();
    } else {
        updateScrollBars();
    }
}

void SpriteCanvasWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (!m_hasFittedInitial && m_doc && m_doc->currentFrame()) {
        fitToWindow();
    } else {
        updateScrollBars();
    }
}

void SpriteCanvasWidget::updateCursorForTool() {
    switch (m_tool) {
        case EditorTool::Move:
            setCursor(Qt::SizeAllCursor);
            break;
        case EditorTool::Eyedropper:
        case EditorTool::Pencil:
        case EditorTool::Eraser:
        case EditorTool::PaintBucket:
        case EditorTool::Line:
        case EditorTool::Rectangle:
        case EditorTool::FilledRectangle:
        case EditorTool::Selection:
        case EditorTool::Crop:
            setCursor(Qt::CrossCursor);
            break;
    }
}

} // namespace gss
