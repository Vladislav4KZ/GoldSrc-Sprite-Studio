#pragma once

#include "../../core/sprite/SpriteData.h"

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <optional>
#include <vector>

namespace gss {

class DrawingTools {
public:
    static void drawBrushStamp(std::vector<uint8_t>& pixels,
                               int width, int height,
                               int cx, int cy,
                               int brushSize,
                               uint8_t colorIndex);

    static void drawLine(std::vector<uint8_t>& pixels,
                         int width, int height,
                         QPoint p0, QPoint p1,
                         int brushSize,
                         uint8_t colorIndex);

    static void drawRectangle(std::vector<uint8_t>& pixels,
                              int width, int height,
                              QRect rect,
                              int brushSize,
                              uint8_t colorIndex,
                              bool filled);

    static void floodFill(std::vector<uint8_t>& pixels,
                          int width, int height,
                          QPoint seed,
                          uint8_t replacementColor);

    static void shiftPixels(std::vector<uint8_t>& pixels,
                            int width, int height,
                            int dx, int dy,
                            uint8_t fillIndex,
                            const QRect& selectionRect = QRect());

    // Overlay-aware helpers for un-indexed custom FG/BG colors
    static void drawBrushStampWithOverlay(std::vector<uint8_t>& pixels,
                                          QImage& overlay,
                                          int width, int height,
                                          int cx, int cy,
                                          int brushSize,
                                          uint8_t fallbackIndex,
                                          const std::optional<QColor>& customRgb);

    static void drawLineWithOverlay(std::vector<uint8_t>& pixels,
                                    QImage& overlay,
                                    int width, int height,
                                    QPoint p0, QPoint p1,
                                    int brushSize,
                                    uint8_t fallbackIndex,
                                    const std::optional<QColor>& customRgb);

    static void drawRectangleWithOverlay(std::vector<uint8_t>& pixels,
                                         QImage& overlay,
                                         int width, int height,
                                         QRect rect,
                                         int brushSize,
                                         uint8_t fallbackIndex,
                                         const std::optional<QColor>& customRgb,
                                         bool filled);

    static void floodFillWithOverlay(std::vector<uint8_t>& pixels,
                                     QImage& overlay,
                                     int width, int height,
                                     QPoint seed,
                                     uint8_t fallbackIndex,
                                     const std::optional<QColor>& customRgb);

    static void shiftPixelsWithOverlay(std::vector<uint8_t>& pixels,
                                       QImage& overlay,
                                       int width, int height,
                                       int dx, int dy,
                                       uint8_t fillIndex,
                                       const std::optional<QColor>& customFillRgb,
                                       const QRect& selectionRect = QRect());
};

} // namespace gss
