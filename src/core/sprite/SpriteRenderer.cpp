#include "SpriteRenderer.h"

#include <QPainter>
#include <algorithm>

namespace gss {

QImage SpriteRenderer::renderFrameToRgba(const SpriteSubFrame& frame,
                                         const SpriteData& sprite,
                                         bool additiveAlphaPreview) {
    if (!frame.isValid()) {
        return QImage();
    }

    QImage img(frame.width, frame.height, QImage::Format_RGBA8888);
    const auto& pal = sprite.palette;
    const uint16_t palCount = sprite.paletteCount;

    for (int y = 0; y < frame.height; ++y) {
        uint8_t* dst = img.scanLine(y);
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(frame.width);

        for (int x = 0; x < frame.width; ++x) {
            const uint8_t idx = frame.pixels[rowOffset + static_cast<size_t>(x)];
            const RgbColor c = (idx < palCount) ? pal[idx] : RgbColor{0, 0, 0};

            uint8_t r = c.r;
            uint8_t g = c.g;
            uint8_t b = c.b;
            uint8_t a = 255;

            switch (sprite.texFormat) {
                case SpriteTexFormat::Normal:
                    a = 255;
                    break;
                case SpriteTexFormat::Additive:
                    if (additiveAlphaPreview) {
                        const uint8_t maxChan = std::max({r, g, b});
                        a = maxChan;
                    }
                    break;
                case SpriteTexFormat::IndexAlpha: {
                    const RgbColor tint = pal[255];
                    r = tint.r;
                    g = tint.g;
                    b = tint.b;
                    a = idx;
                    break;
                }
                case SpriteTexFormat::AlphaTest:
                    if (idx == 255) {
                        r = 0;
                        g = 0;
                        b = 0;
                        a = 0;
                    } else {
                        a = 255;
                    }
                    break;
            }

            const int p = x * 4;
            dst[p + 0] = r;
            dst[p + 1] = g;
            dst[p + 2] = b;
            dst[p + 3] = a;
        }
    }
    return img;
}

QImage SpriteRenderer::renderFrameOnBackground(const SpriteSubFrame& frame,
                                               const SpriteData& sprite,
                                               const QColor& background) {
    if (!frame.isValid()) {
        return QImage();
    }

    if (sprite.texFormat != SpriteTexFormat::Additive) {
        QImage out(frame.width, frame.height, QImage::Format_RGBA8888);
        out.fill(background);
        QPainter painter(&out);
        painter.drawImage(0, 0, renderFrameToRgba(frame, sprite, true));
        return out;
    }

    // True additive composite: dst = clamp(bg + src, 0, 255)
    QImage out(frame.width, frame.height, QImage::Format_RGBA8888);
    const int bgR = background.red();
    const int bgG = background.green();
    const int bgB = background.blue();
    const auto& pal = sprite.palette;
    const uint16_t palCount = sprite.paletteCount;

    for (int y = 0; y < frame.height; ++y) {
        uint8_t* dst = out.scanLine(y);
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(frame.width);
        for (int x = 0; x < frame.width; ++x) {
            const uint8_t idx = frame.pixels[rowOffset + static_cast<size_t>(x)];
            const RgbColor c = (idx < palCount) ? pal[idx] : RgbColor{0, 0, 0};
            const int p = x * 4;
            dst[p + 0] = static_cast<uint8_t>(std::min(255, bgR + static_cast<int>(c.r)));
            dst[p + 1] = static_cast<uint8_t>(std::min(255, bgG + static_cast<int>(c.g)));
            dst[p + 2] = static_cast<uint8_t>(std::min(255, bgB + static_cast<int>(c.b)));
            dst[p + 3] = 255;
        }
    }
    return out;
}

QImage SpriteRenderer::renderThumbnail(const SpriteSubFrame& frame,
                                       const SpriteData& sprite,
                                       int targetSize) {
    QImage rgba = renderFrameToRgba(frame, sprite, true);
    if (rgba.isNull() || targetSize <= 0) {
        return QImage();
    }

    QImage thumb(targetSize, targetSize, QImage::Format_RGBA8888);
    thumb.fill(Qt::transparent);

    // Nearest-neighbor aspect-fit
    const double scale = std::min(static_cast<double>(targetSize) / rgba.width(),
                                  static_cast<double>(targetSize) / rgba.height());
    const int drawW = std::max(1, static_cast<int>(std::round(rgba.width() * scale)));
    const int drawH = std::max(1, static_cast<int>(std::round(rgba.height() * scale)));
    const int dx = (targetSize - drawW) / 2;
    const int dy = (targetSize - drawH) / 2;

    QPainter painter(&thumb);
    const QRect targetRect(dx, dy, drawW, drawH);
    const int cs = 6;
    const QColor c1(168, 172, 180);
    const QColor c2(208, 212, 220);
    for (int y = targetRect.top(); y <= targetRect.bottom(); y += cs) {
        for (int x = targetRect.left(); x <= targetRect.right(); x += cs) {
            const bool alt = (((x - targetRect.left()) / cs) + ((y - targetRect.top()) / cs)) & 1;
            const int cw = std::min(cs, targetRect.right() - x + 1);
            const int ch = std::min(cs, targetRect.bottom() - y + 1);
            painter.fillRect(x, y, cw, ch, alt ? c1 : c2);
        }
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(targetRect, rgba);
    painter.setPen(QColor(90, 96, 108, 160));
    painter.drawRect(targetRect.adjusted(0, 0, -1, -1));
    return thumb;
}

} // namespace gss
