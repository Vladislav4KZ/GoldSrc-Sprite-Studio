#include "DrawingTools.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace gss {

void DrawingTools::drawBrushStamp(std::vector<uint8_t>& pixels,
                                  int width, int height,
                                  int cx, int cy,
                                  int brushSize,
                                  uint8_t colorIndex) {
    if (width <= 0 || height <= 0 ||
        pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) {
        return;
    }
    const int size = std::clamp(brushSize, 1, 32);
    const int half = size / 2;
    const int startX = cx - half;
    const int startY = cy - half;

    for (int dy = 0; dy < size; ++dy) {
        const int py = startY + dy;
        if (py < 0 || py >= height) continue;
        for (int dx = 0; dx < size; ++dx) {
            const int px = startX + dx;
            if (px < 0 || px >= width) continue;
            pixels[static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px)] = colorIndex;
        }
    }
}

void DrawingTools::drawLine(std::vector<uint8_t>& pixels,
                            int width, int height,
                            QPoint p0, QPoint p1,
                            int brushSize,
                            uint8_t colorIndex) {
    int x0 = p0.x();
    int y0 = p0.y();
    const int x1 = p1.x();
    const int y1 = p1.y();

    const int dx = std::abs(x1 - x0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        drawBrushStamp(pixels, width, height, x0, y0, brushSize, colorIndex);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void DrawingTools::drawRectangle(std::vector<uint8_t>& pixels,
                                 int width, int height,
                                 QRect rect,
                                 int brushSize,
                                 uint8_t colorIndex,
                                 bool filled) {
    const QRect r = rect.normalized();
    if (filled) {
        for (int y = r.top(); y <= r.bottom(); ++y) {
            if (y < 0 || y >= height) continue;
            for (int x = r.left(); x <= r.right(); ++x) {
                if (x < 0 || x >= width) continue;
                pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] = colorIndex;
            }
        }
        return;
    }

    drawLine(pixels, width, height, r.topLeft(), r.topRight(), brushSize, colorIndex);
    drawLine(pixels, width, height, r.topRight(), r.bottomRight(), brushSize, colorIndex);
    drawLine(pixels, width, height, r.bottomRight(), r.bottomLeft(), brushSize, colorIndex);
    drawLine(pixels, width, height, r.bottomLeft(), r.topLeft(), brushSize, colorIndex);
}

void DrawingTools::floodFill(std::vector<uint8_t>& pixels,
                             int width, int height,
                             QPoint seed,
                             uint8_t replacementColor) {
    if (seed.x() < 0 || seed.y() < 0 || seed.x() >= width || seed.y() >= height) {
        return;
    }
    if (pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) {
        return;
    }

    const uint8_t targetColor = pixels[static_cast<size_t>(seed.y()) * width + seed.x()];
    if (targetColor == replacementColor) {
        return;
    }

    std::queue<QPoint> q;
    q.push(seed);
    pixels[static_cast<size_t>(seed.y()) * width + seed.x()] = replacementColor;

    while (!q.empty()) {
        const QPoint p = q.front();
        q.pop();

        const QPoint neighbors[4] = {
            QPoint(p.x() - 1, p.y()),
            QPoint(p.x() + 1, p.y()),
            QPoint(p.x(), p.y() - 1),
            QPoint(p.x(), p.y() + 1)
        };
        for (const QPoint& np : neighbors) {
            if (np.x() < 0 || np.y() < 0 || np.x() >= width || np.y() >= height) {
                continue;
            }
            const size_t idx = static_cast<size_t>(np.y()) * static_cast<size_t>(width) + static_cast<size_t>(np.x());
            if (pixels[idx] == targetColor) {
                pixels[idx] = replacementColor;
                q.push(np);
            }
        }
    }
}

void DrawingTools::shiftPixels(std::vector<uint8_t>& pixels,
                               int width, int height,
                               int dx, int dy,
                               uint8_t fillIndex,
                               const QRect& selectionRect) {
    if ((dx == 0 && dy == 0) || width <= 0 || height <= 0 ||
        pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) {
        return;
    }

    const std::vector<uint8_t> src = pixels;
    if (selectionRect.isNull()) {
        std::fill(pixels.begin(), pixels.end(), fillIndex);
        for (int y = 0; y < height; ++y) {
            const int ny = y + dy;
            if (ny < 0 || ny >= height) continue;
            for (int x = 0; x < width; ++x) {
                const int nx = x + dx;
                if (nx < 0 || nx >= width) continue;
                pixels[static_cast<size_t>(ny) * width + nx] = src[static_cast<size_t>(y) * width + x];
            }
        }
        return;
    }

    const QRect r = selectionRect.intersected(QRect(0, 0, width, height));
    if (r.isEmpty()) return;

    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            pixels[static_cast<size_t>(y) * width + x] = fillIndex;
        }
    }
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const int ny = y + dy;
        if (ny < 0 || ny >= height) continue;
        for (int x = r.left(); x <= r.right(); ++x) {
            const int nx = x + dx;
            if (nx < 0 || nx >= width) continue;
            pixels[static_cast<size_t>(ny) * width + nx] = src[static_cast<size_t>(y) * width + x];
        }
    }
}

namespace {

void ensureOverlayImage(QImage& overlay, int width, int height) {
    if (overlay.isNull() || overlay.width() != width || overlay.height() != height ||
        overlay.format() != QImage::Format_RGBA8888) {
        QImage fresh(width, height, QImage::Format_RGBA8888);
        fresh.fill(Qt::transparent);
        if (!overlay.isNull() && overlay.width() == width && overlay.height() == height) {
            fresh = overlay.convertToFormat(QImage::Format_RGBA8888);
        }
        overlay = std::move(fresh);
    }
}

inline void setOverlayPixel(QImage& overlay, int x, int y, const std::optional<QColor>& customRgb) {
    if (overlay.isNull()) return;
    uint8_t* line = overlay.scanLine(y);
    if (customRgb.has_value()) {
        line[x * 4 + 0] = static_cast<uint8_t>(customRgb->red());
        line[x * 4 + 1] = static_cast<uint8_t>(customRgb->green());
        line[x * 4 + 2] = static_cast<uint8_t>(customRgb->blue());
        line[x * 4 + 3] = 255;
    } else {
        line[x * 4 + 0] = 0;
        line[x * 4 + 1] = 0;
        line[x * 4 + 2] = 0;
        line[x * 4 + 3] = 0;
    }
}

inline uint32_t effectivePixelKey(const std::vector<uint8_t>& pixels,
                                  const QImage& overlay,
                                  int width,
                                  int x,
                                  int y) {
    if (!overlay.isNull() && overlay.width() == width) {
        const uint8_t* line = overlay.constScanLine(y);
        if (line[x * 4 + 3] > 0) {
            return 0x01000000u |
                   (static_cast<uint32_t>(line[x * 4 + 0]) << 16) |
                   (static_cast<uint32_t>(line[x * 4 + 1]) << 8) |
                   static_cast<uint32_t>(line[x * 4 + 2]);
        }
    }
    return static_cast<uint32_t>(pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]);
}

} // namespace

void DrawingTools::drawBrushStampWithOverlay(std::vector<uint8_t>& pixels,
                                             QImage& overlay,
                                             int width, int height,
                                             int cx, int cy,
                                             int brushSize,
                                             uint8_t fallbackIndex,
                                             const std::optional<QColor>& customRgb) {
    if (width <= 0 || height <= 0 ||
        pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) {
        return;
    }
    if (customRgb.has_value()) {
        ensureOverlayImage(overlay, width, height);
    }

    const int size = std::clamp(brushSize, 1, 32);
    const int half = size / 2;
    const int startX = cx - half;
    const int startY = cy - half;

    for (int dy = 0; dy < size; ++dy) {
        const int py = startY + dy;
        if (py < 0 || py >= height) continue;
        for (int dx = 0; dx < size; ++dx) {
            const int px = startX + dx;
            if (px < 0 || px >= width) continue;
            pixels[static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px)] = fallbackIndex;
            setOverlayPixel(overlay, px, py, customRgb);
        }
    }
}

void DrawingTools::drawLineWithOverlay(std::vector<uint8_t>& pixels,
                                       QImage& overlay,
                                       int width, int height,
                                       QPoint p0, QPoint p1,
                                       int brushSize,
                                       uint8_t fallbackIndex,
                                       const std::optional<QColor>& customRgb) {
    int x0 = p0.x();
    int y0 = p0.y();
    const int x1 = p1.x();
    const int y1 = p1.y();

    const int dx = std::abs(x1 - x0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        drawBrushStampWithOverlay(pixels, overlay, width, height, x0, y0, brushSize, fallbackIndex, customRgb);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void DrawingTools::drawRectangleWithOverlay(std::vector<uint8_t>& pixels,
                                            QImage& overlay,
                                            int width, int height,
                                            QRect rect,
                                            int brushSize,
                                            uint8_t fallbackIndex,
                                            const std::optional<QColor>& customRgb,
                                            bool filled) {
    const QRect r = rect.normalized();
    if (filled) {
        if (customRgb.has_value()) {
            ensureOverlayImage(overlay, width, height);
        }
        for (int y = r.top(); y <= r.bottom(); ++y) {
            if (y < 0 || y >= height) continue;
            for (int x = r.left(); x <= r.right(); ++x) {
                if (x < 0 || x >= width) continue;
                pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] = fallbackIndex;
                setOverlayPixel(overlay, x, y, customRgb);
            }
        }
        return;
    }

    drawLineWithOverlay(pixels, overlay, width, height, r.topLeft(), r.topRight(), brushSize, fallbackIndex, customRgb);
    drawLineWithOverlay(pixels, overlay, width, height, r.topRight(), r.bottomRight(), brushSize, fallbackIndex, customRgb);
    drawLineWithOverlay(pixels, overlay, width, height, r.bottomRight(), r.bottomLeft(), brushSize, fallbackIndex, customRgb);
    drawLineWithOverlay(pixels, overlay, width, height, r.bottomLeft(), r.topLeft(), brushSize, fallbackIndex, customRgb);
}

void DrawingTools::floodFillWithOverlay(std::vector<uint8_t>& pixels,
                                        QImage& overlay,
                                        int width, int height,
                                        QPoint seed,
                                        uint8_t fallbackIndex,
                                        const std::optional<QColor>& customRgb) {
    if (seed.x() < 0 || seed.y() < 0 || seed.x() >= width || seed.y() >= height) {
        return;
    }
    if (pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) {
        return;
    }

    if (!overlay.isNull() && overlay.format() != QImage::Format_RGBA8888) {
        overlay = overlay.convertToFormat(QImage::Format_RGBA8888);
    }

    const uint32_t targetKey = effectivePixelKey(pixels, overlay, width, seed.x(), seed.y());
    const uint32_t replacementKey = customRgb.has_value()
        ? (0x01000000u |
           (static_cast<uint32_t>(customRgb->red()) << 16) |
           (static_cast<uint32_t>(customRgb->green()) << 8) |
           static_cast<uint32_t>(customRgb->blue()))
        : static_cast<uint32_t>(fallbackIndex);

    if (targetKey == replacementKey) {
        return;
    }

    if (customRgb.has_value()) {
        ensureOverlayImage(overlay, width, height);
    }

    std::queue<QPoint> q;
    q.push(seed);
    pixels[static_cast<size_t>(seed.y()) * width + seed.x()] = fallbackIndex;
    setOverlayPixel(overlay, seed.x(), seed.y(), customRgb);

    while (!q.empty()) {
        const QPoint p = q.front();
        q.pop();

        const QPoint neighbors[4] = {
            QPoint(p.x() - 1, p.y()),
            QPoint(p.x() + 1, p.y()),
            QPoint(p.x(), p.y() - 1),
            QPoint(p.x(), p.y() + 1)
        };
        for (const QPoint& np : neighbors) {
            if (np.x() < 0 || np.y() < 0 || np.x() >= width || np.y() >= height) {
                continue;
            }
            if (effectivePixelKey(pixels, overlay, width, np.x(), np.y()) == targetKey) {
                pixels[static_cast<size_t>(np.y()) * width + np.x()] = fallbackIndex;
                setOverlayPixel(overlay, np.x(), np.y(), customRgb);
                q.push(np);
            }
        }
    }
}

void DrawingTools::shiftPixelsWithOverlay(std::vector<uint8_t>& pixels,
                                          QImage& overlay,
                                          int width, int height,
                                          int dx, int dy,
                                          uint8_t fillIndex,
                                          const std::optional<QColor>& customFillRgb,
                                          const QRect& selectionRect) {
    shiftPixels(pixels, width, height, dx, dy, fillIndex, selectionRect);
    if ((dx == 0 && dy == 0) || width <= 0 || height <= 0) {
        return;
    }
    if (overlay.isNull() && !customFillRgb.has_value()) {
        return;
    }

    ensureOverlayImage(overlay, width, height);
    const QImage src = overlay;

    if (selectionRect.isNull()) {
        overlay.fill(customFillRgb.has_value()
                         ? QColor(customFillRgb->red(), customFillRgb->green(), customFillRgb->blue(), 255)
                         : Qt::transparent);
        for (int y = 0; y < height; ++y) {
            const int ny = y + dy;
            if (ny < 0 || ny >= height) continue;
            const uint8_t* srcLine = src.constScanLine(y);
            uint8_t* dstLine = overlay.scanLine(ny);
            for (int x = 0; x < width; ++x) {
                const int nx = x + dx;
                if (nx < 0 || nx >= width) continue;
                for (int c = 0; c < 4; ++c) {
                    dstLine[nx * 4 + c] = srcLine[x * 4 + c];
                }
            }
        }
        return;
    }

    const QRect r = selectionRect.intersected(QRect(0, 0, width, height));
    if (r.isEmpty()) return;

    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            setOverlayPixel(overlay, x, y, customFillRgb);
        }
    }
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const int ny = y + dy;
        if (ny < 0 || ny >= height) continue;
        const uint8_t* srcLine = src.constScanLine(y);
        uint8_t* dstLine = overlay.scanLine(ny);
        for (int x = r.left(); x <= r.right(); ++x) {
            const int nx = x + dx;
            if (nx < 0 || nx >= width) continue;
            for (int c = 0; c < 4; ++c) {
                dstLine[nx * 4 + c] = srcLine[x * 4 + c];
            }
        }
    }
}

} // namespace gss
