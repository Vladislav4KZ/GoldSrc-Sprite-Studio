#include "SpriteDocument.h"
#include "../palette/PaletteUtils.h"
#include "../sprite/SpriteRenderer.h"
#include "../../io/spr/SprReader.h"
#include "../../io/spr/SprWriter.h"

#include <QFileInfo>
#include <QPainter>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <set>
#include <unordered_map>

namespace gss {

namespace {

bool overlayHasPixels(const QImage& img) {
    if (img.isNull()) return false;
    const QImage rgba = (img.format() == QImage::Format_RGBA8888)
        ? img
        : img.convertToFormat(QImage::Format_RGBA8888);
    for (int y = 0; y < rgba.height(); ++y) {
        const uint8_t* line = rgba.constScanLine(y);
        for (int x = 0; x < rgba.width(); ++x) {
            if (line[x * 4 + 3] > 0) return true;
        }
    }
    return false;
}

void pruneEmptyOverlays(CustomOverlayMap& overlays) {
    for (auto it = overlays.begin(); it != overlays.end(); ) {
        if (!overlayHasPixels(it->second)) {
            it = overlays.erase(it);
        } else {
            ++it;
        }
    }
}

uint32_t packRgb(const RgbColor& c) {
    return (static_cast<uint32_t>(c.r) << 16) |
           (static_cast<uint32_t>(c.g) << 8) |
           static_cast<uint32_t>(c.b);
}

RgbColor unpackRgb(uint32_t key) {
    return RgbColor{
        static_cast<uint8_t>((key >> 16) & 0xFF),
        static_cast<uint8_t>((key >> 8) & 0xFF),
        static_cast<uint8_t>(key & 0xFF)
    };
}

} // namespace

SpriteDocument::SpriteDocument(QObject* parent)
    : SpriteDocument(SpriteData::createEmpty(), QString(), parent) {}

SpriteDocument::SpriteDocument(SpriteData data, const QString& filePath, QObject* parent)
    : QObject(parent),
      m_sprite(std::move(data)),
      m_filePath(filePath) {
    m_secondaryColor = (m_sprite.texFormat == SpriteTexFormat::AlphaTest) ? 255 : 0;
    m_selectedFrames = frameCount() > 0 ? QList<int>{0} : QList<int>{};

    connect(&m_undoStack, &QUndoStack::cleanChanged, this, &SpriteDocument::cleanChanged);
}

void SpriteDocument::setFilePath(const QString& path) {
    if (m_filePath != path) {
        m_filePath = path;
        emit filePathChanged(m_filePath);
    }
}

QString SpriteDocument::displayName() const {
    if (!m_filePath.isEmpty()) {
        return QFileInfo(m_filePath).fileName();
    }
    return m_untitledName;
}

void SpriteDocument::setUntitledName(const QString& name) {
    m_untitledName = name;
    emit filePathChanged(m_filePath);
}

void SpriteDocument::setCurrentFrameIndex(int flatIndex) {
    const int total = frameCount();
    if (total <= 0) {
        m_currentFrame = 0;
        return;
    }
    const int clamped = std::clamp(flatIndex, 0, total - 1);
    if (m_currentFrame != clamped) {
        m_currentFrame = clamped;
        if (!m_selectedFrames.contains(clamped)) {
            m_selectedFrames = {clamped};
            emit selectedFramesChanged(m_selectedFrames);
        }
        emit currentFrameChanged(m_currentFrame);
    }
}

const SpriteSubFrame* SpriteDocument::currentFrame() const {
    return m_sprite.displayFrameAt(m_currentFrame);
}

SpriteSubFrame* SpriteDocument::currentFrameMutable() {
    return m_sprite.displayFrameAt(m_currentFrame);
}

void SpriteDocument::setSelectedFrames(const QList<int>& indices) {
    QList<int> valid;
    const int total = frameCount();
    for (int idx : indices) {
        if (idx >= 0 && idx < total && !valid.contains(idx)) {
            valid.append(idx);
        }
    }
    if (valid.isEmpty() && total > 0) {
        valid.append(std::clamp(m_currentFrame, 0, total - 1));
    }
    m_selectedFrames = valid;
    emit selectedFramesChanged(m_selectedFrames);
}

int SpriteDocument::findExactPaletteIndex(const RgbColor& color,
                                          const std::array<RgbColor, 256>& palette,
                                          SpriteTexFormat fmt) {
    const int limit = (fmt == SpriteTexFormat::AlphaTest) ? 255 : 256;
    for (int i = 0; i < limit; ++i) {
        if (palette[i] == color) {
            return i;
        }
    }
    return -1;
}

QColor SpriteDocument::primaryColor() const {
    if (m_customPrimaryColor.has_value()) {
        return QColor(m_customPrimaryColor->r, m_customPrimaryColor->g, m_customPrimaryColor->b);
    }
    const RgbColor c = m_sprite.palette[m_primaryColor];
    return QColor(c.r, c.g, c.b);
}

QColor SpriteDocument::secondaryColor() const {
    if (m_customSecondaryColor.has_value()) {
        return QColor(m_customSecondaryColor->r, m_customSecondaryColor->g, m_customSecondaryColor->b);
    }
    const RgbColor c = m_sprite.palette[m_secondaryColor];
    return QColor(c.r, c.g, c.b);
}

void SpriteDocument::setPrimaryColorIndex(uint8_t index) {
    const bool changed = (m_primaryColor != index) || m_customPrimaryColor.has_value();
    m_primaryColor = index;
    m_customPrimaryColor.reset();
    if (changed) {
        emit activeColorsChanged(m_primaryColor, m_secondaryColor);
    }
}

void SpriteDocument::setSecondaryColorIndex(uint8_t index) {
    const bool changed = (m_secondaryColor != index) || m_customSecondaryColor.has_value();
    m_secondaryColor = index;
    m_customSecondaryColor.reset();
    if (changed) {
        emit activeColorsChanged(m_primaryColor, m_secondaryColor);
    }
}

void SpriteDocument::setPrimaryColor(const QColor& color) {
    if (!color.isValid()) return;
    const RgbColor rgb{
        static_cast<uint8_t>(color.red()),
        static_cast<uint8_t>(color.green()),
        static_cast<uint8_t>(color.blue())
    };
    const bool isAlpha = (m_sprite.texFormat == SpriteTexFormat::AlphaTest);
    const int exact = findExactPaletteIndex(rgb, m_sprite.palette, m_sprite.texFormat);
    if (exact >= 0) {
        setPrimaryColorIndex(static_cast<uint8_t>(exact));
        return;
    }
    m_customPrimaryColor = rgb;
    m_primaryColor = PaletteUtils::findNearestColor(
        rgb, m_sprite.palette, isAlpha ? 255 : 256, isAlpha ? 255 : -1);
    emit activeColorsChanged(m_primaryColor, m_secondaryColor);
}

void SpriteDocument::setSecondaryColor(const QColor& color) {
    if (!color.isValid()) return;
    const RgbColor rgb{
        static_cast<uint8_t>(color.red()),
        static_cast<uint8_t>(color.green()),
        static_cast<uint8_t>(color.blue())
    };
    const bool isAlpha = (m_sprite.texFormat == SpriteTexFormat::AlphaTest);
    const int exact = findExactPaletteIndex(rgb, m_sprite.palette, m_sprite.texFormat);
    if (exact >= 0) {
        setSecondaryColorIndex(static_cast<uint8_t>(exact));
        return;
    }
    m_customSecondaryColor = rgb;
    m_secondaryColor = PaletteUtils::findNearestColor(
        rgb, m_sprite.palette, isAlpha ? 255 : 256, isAlpha ? 255 : -1);
    emit activeColorsChanged(m_primaryColor, m_secondaryColor);
}

void SpriteDocument::swapPrimarySecondaryColors() {
    std::swap(m_primaryColor, m_secondaryColor);
    std::swap(m_customPrimaryColor, m_customSecondaryColor);
    emit activeColorsChanged(m_primaryColor, m_secondaryColor);
}

void SpriteDocument::refreshActiveColorBindings() {
    const bool isAlpha = (m_sprite.texFormat == SpriteTexFormat::AlphaTest);
    if (m_customPrimaryColor.has_value()) {
        const int exact = findExactPaletteIndex(*m_customPrimaryColor, m_sprite.palette, m_sprite.texFormat);
        if (exact >= 0) {
            m_primaryColor = static_cast<uint8_t>(exact);
            m_customPrimaryColor.reset();
        } else {
            m_primaryColor = PaletteUtils::findNearestColor(
                *m_customPrimaryColor, m_sprite.palette, isAlpha ? 255 : 256, isAlpha ? 255 : -1);
        }
    }
    if (m_customSecondaryColor.has_value()) {
        const int exact = findExactPaletteIndex(*m_customSecondaryColor, m_sprite.palette, m_sprite.texFormat);
        if (exact >= 0) {
            m_secondaryColor = static_cast<uint8_t>(exact);
            m_customSecondaryColor.reset();
        } else {
            m_secondaryColor = PaletteUtils::findNearestColor(
                *m_customSecondaryColor, m_sprite.palette, isAlpha ? 255 : 256, isAlpha ? 255 : -1);
        }
    }
    emit activeColorsChanged(m_primaryColor, m_secondaryColor);
}

QImage SpriteDocument::customOverlayAt(int flatIndex) const {
    const auto it = m_customOverlays.find(flatIndex);
    if (it != m_customOverlays.end()) {
        return it->second;
    }
    return QImage();
}

bool SpriteDocument::hasAnyCustomOverlays() const {
    for (const auto& [_, img] : m_customOverlays) {
        if (overlayHasPixels(img)) return true;
    }
    return false;
}

QColor SpriteDocument::pixelDisplayColor(int flatIndex, int x, int y, bool* isTransparent) const {
    const SpriteSubFrame* sub = m_sprite.displayFrameAt(flatIndex);
    if (!sub || x < 0 || y < 0 || x >= sub->width || y >= sub->height) {
        if (isTransparent) *isTransparent = true;
        return QColor();
    }

    const QImage ov = customOverlayAt(flatIndex);
    if (!ov.isNull() && ov.width() == sub->width && ov.height() == sub->height) {
        const QColor ovc = ov.pixelColor(x, y);
        if (ovc.alpha() > 0) {
            if (isTransparent) *isTransparent = false;
            return QColor(ovc.red(), ovc.green(), ovc.blue());
        }
    }

    const uint8_t idx = sub->pixelAt(x, y);
    if (m_sprite.texFormat == SpriteTexFormat::AlphaTest && idx == 255) {
        if (isTransparent) *isTransparent = true;
        return QColor(m_sprite.palette[255].r, m_sprite.palette[255].g, m_sprite.palette[255].b);
    }
    if (isTransparent) *isTransparent = false;
    const RgbColor c = m_sprite.palette[idx];
    return QColor(c.r, c.g, c.b);
}

QImage SpriteDocument::renderCompositeRgba(const SpriteSubFrame& frame,
                                           const SpriteData& sprite,
                                           const QImage& overlay,
                                           bool additiveAlphaPreview) {
    if (!frame.isValid()) return QImage();

    QImage img = SpriteRenderer::renderFrameToRgba(frame, sprite, additiveAlphaPreview);
    if (!overlay.isNull() && overlay.width() == img.width() && overlay.height() == img.height()) {
        const QImage ovRgba = (overlay.format() == QImage::Format_RGBA8888)
            ? overlay
            : overlay.convertToFormat(QImage::Format_RGBA8888);
        for (int y = 0; y < img.height(); ++y) {
            uint8_t* dst = img.scanLine(y);
            const uint8_t* src = ovRgba.constScanLine(y);
            for (int x = 0; x < img.width(); ++x) {
                if (src[x * 4 + 3] > 0) {
                    const uint8_t r = src[x * 4 + 0];
                    const uint8_t g = src[x * 4 + 1];
                    const uint8_t b = src[x * 4 + 2];
                    dst[x * 4 + 0] = r;
                    dst[x * 4 + 1] = g;
                    dst[x * 4 + 2] = b;
                    dst[x * 4 + 3] = (sprite.texFormat == SpriteTexFormat::Additive && additiveAlphaPreview)
                        ? std::max({r, g, b})
                        : 255;
                }
            }
        }
    }
    return img;
}

QImage SpriteDocument::renderCompositeOnBackground(const SpriteSubFrame& frame,
                                                   const SpriteData& sprite,
                                                   const QImage& overlay,
                                                   const QColor& background) {
    if (!frame.isValid()) return QImage();

    QImage img = SpriteRenderer::renderFrameOnBackground(frame, sprite, background);
    if (!overlay.isNull() && overlay.width() == img.width() && overlay.height() == img.height()) {
        const QImage ovRgba = (overlay.format() == QImage::Format_RGBA8888)
            ? overlay
            : overlay.convertToFormat(QImage::Format_RGBA8888);
        const int bgR = background.red();
        const int bgG = background.green();
        const int bgB = background.blue();
        const bool isAdditive = (sprite.texFormat == SpriteTexFormat::Additive);
        for (int y = 0; y < img.height(); ++y) {
            uint8_t* dst = img.scanLine(y);
            const uint8_t* src = ovRgba.constScanLine(y);
            for (int x = 0; x < img.width(); ++x) {
                if (src[x * 4 + 3] > 0) {
                    if (isAdditive) {
                        dst[x * 4 + 0] = static_cast<uint8_t>(std::min(255, bgR + static_cast<int>(src[x * 4 + 0])));
                        dst[x * 4 + 1] = static_cast<uint8_t>(std::min(255, bgG + static_cast<int>(src[x * 4 + 1])));
                        dst[x * 4 + 2] = static_cast<uint8_t>(std::min(255, bgB + static_cast<int>(src[x * 4 + 2])));
                    } else {
                        dst[x * 4 + 0] = src[x * 4 + 0];
                        dst[x * 4 + 1] = src[x * 4 + 1];
                        dst[x * 4 + 2] = src[x * 4 + 2];
                    }
                    dst[x * 4 + 3] = 255;
                }
            }
        }
    }
    return img;
}

QImage SpriteDocument::renderFrameRgba(int flatIndex, bool additiveAlphaPreview) const {
    const SpriteSubFrame* sub = m_sprite.displayFrameAt(flatIndex);
    if (!sub || !sub->isValid()) return QImage();
    return renderCompositeRgba(*sub, m_sprite, customOverlayAt(flatIndex), additiveAlphaPreview);
}

QImage SpriteDocument::renderFrameOnBackground(int flatIndex, const QColor& background) const {
    const SpriteSubFrame* sub = m_sprite.displayFrameAt(flatIndex);
    if (!sub || !sub->isValid()) return QImage();
    return renderCompositeOnBackground(*sub, m_sprite, customOverlayAt(flatIndex), background);
}

QImage SpriteDocument::renderFrameThumbnail(int flatIndex, int targetSize) const {
    QImage rgba = renderFrameRgba(flatIndex, true);
    if (rgba.isNull() || targetSize <= 0) {
        return QImage();
    }

    QImage thumb(targetSize, targetSize, QImage::Format_RGBA8888);
    thumb.fill(Qt::transparent);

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

void SpriteDocument::setSelectionRect(const QRect& rect) {
    const SpriteSubFrame* sub = currentFrame();
    QRect bounded = sub ? rect.intersected(QRect(0, 0, sub->width, sub->height)) : QRect();
    if (bounded.width() <= 0 || bounded.height() <= 0) {
        bounded = QRect();
    }
    if (m_selectionRect != bounded) {
        m_selectionRect = bounded;
        emit selectionChanged(m_selectionRect);
    }
}

void SpriteDocument::clearSelection() {
    if (!m_selectionRect.isNull()) {
        m_selectionRect = QRect();
        emit selectionChanged(m_selectionRect);
    }
}

void SpriteDocument::selectAll() {
    if (const SpriteSubFrame* sub = currentFrame()) {
        setSelectionRect(QRect(0, 0, sub->width, sub->height));
    }
}

void SpriteDocument::commitFramePixels(int flatIndex,
                                       std::vector<uint8_t> oldPixels,
                                       std::vector<uint8_t> newPixels,
                                       const QString& actionText) {
    if (oldPixels == newPixels) return;
    m_undoStack.push(new EditFramePixelsCommand(
        this, flatIndex, std::move(oldPixels), std::move(newPixels), actionText));
}

void SpriteDocument::commitFramePixels(int flatIndex,
                                       std::vector<uint8_t> oldPixels,
                                       std::vector<uint8_t> newPixels,
                                       QImage oldOverlay,
                                       QImage newOverlay,
                                       const QString& actionText) {
    if (oldPixels == newPixels && oldOverlay == newOverlay) return;
    m_undoStack.push(new EditFramePixelsCommand(
        this, flatIndex, std::move(oldPixels), std::move(newPixels),
        std::move(oldOverlay), std::move(newOverlay), actionText));
}

void SpriteDocument::setPaletteColor(int index, RgbColor newColor, const QString& actionText) {
    if (index < 0 || index >= 256) return;
    const RgbColor oldColor = m_sprite.palette[index];
    if (oldColor == newColor) return;
    m_undoStack.push(new EditPaletteEntryCommand(this, index, oldColor, newColor, actionText));
}

void SpriteDocument::replacePalette(const std::array<RgbColor, 256>& newPalette,
                                    bool remapExistingPixels,
                                    DitherMode dither,
                                    const QString& actionText) {
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;
    after.palette = newPalette;
    after.paletteCount = 256;

    if (remapExistingPixels) {
        const int total = after.totalDisplayFrames();
        for (int i = 0; i < total; ++i) {
            SpriteSubFrame* sub = after.displayFrameAt(i);
            if (!sub) continue;
            const auto ovIt = afterOv.find(i);
            if (ovIt != afterOv.end() && !ovIt->second.isNull()) {
                QImage fullRgba = renderFrameRgba(i, false);
                QuantizeOptions opt;
                opt.targetFormat = after.texFormat;
                opt.dither = dither;
                opt.useCustomPalette = true;
                opt.customPalette = newPalette;
                opt.alphaThreshold = 128;
                sub->pixels = ColorQuantizer::quantizeImage(fullRgba, opt).frame.pixels;
            } else {
                sub->pixels = ColorQuantizer::remapPixels(
                    *sub, before.palette, newPalette, after.texFormat, dither);
            }
        }
        afterOv.clear();
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), m_currentFrame, std::move(afterOv),
        remapExistingPixels ? ReplaceSpriteStateCommand::Scope::Full
                            : ReplaceSpriteStateCommand::Scope::PaletteOnly,
        actionText));
}

void SpriteDocument::regeneratePaletteFromContent(bool allFrames,
                                                  DitherMode dither,
                                                  const QString& actionText) {
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;

    std::vector<QImage> sourceImages;
    const int total = before.totalDisplayFrames();
    if (allFrames) {
        sourceImages.reserve(static_cast<size_t>(total));
        for (int i = 0; i < total; ++i) {
            QImage img = renderFrameRgba(i, false);
            if (!img.isNull()) sourceImages.push_back(std::move(img));
        }
    } else {
        QImage img = renderFrameRgba(m_currentFrame, false);
        if (!img.isNull()) sourceImages.push_back(std::move(img));
    }

    // Collect pinned colors: all custom overlay pixels + any active custom FG/BG colors
    std::vector<RgbColor> pinned;
    std::set<uint32_t> seen;
    auto addPinned = [&](const RgbColor& c) {
        const uint32_t key = packRgb(c);
        if (seen.insert(key).second) {
            pinned.push_back(c);
        }
    };

    for (const auto& [_, ov] : beforeOv) {
        if (ov.isNull()) continue;
        const QImage rgba = (ov.format() == QImage::Format_RGBA8888)
            ? ov
            : ov.convertToFormat(QImage::Format_RGBA8888);
        for (int y = 0; y < rgba.height(); ++y) {
            const uint8_t* line = rgba.constScanLine(y);
            for (int x = 0; x < rgba.width(); ++x) {
                if (line[x * 4 + 3] > 0) {
                    addPinned(RgbColor{line[x * 4 + 0], line[x * 4 + 1], line[x * 4 + 2]});
                }
            }
        }
    }
    if (m_customPrimaryColor.has_value()) addPinned(*m_customPrimaryColor);
    if (m_customSecondaryColor.has_value()) addPinned(*m_customSecondaryColor);

    const bool isAlpha = (after.texFormat == SpriteTexFormat::AlphaTest);
    const int maxC = isAlpha ? 255 : 256;
    auto newPal = ColorQuantizer::generatePalette(sourceImages, maxC, 128, pinned);
    if (isAlpha) {
        newPal[255] = before.palette[255];
    }

    after.palette = newPal;
    after.paletteCount = 256;

    for (int i = 0; i < total; ++i) {
        SpriteSubFrame* sub = after.displayFrameAt(i);
        if (!sub) continue;
        const auto ovIt = beforeOv.find(i);
        if (ovIt != beforeOv.end() && !ovIt->second.isNull()) {
            QImage fullRgba = renderFrameRgba(i, false);
            QuantizeOptions opt;
            opt.targetFormat = after.texFormat;
            opt.dither = dither;
            opt.useCustomPalette = true;
            opt.customPalette = newPal;
            opt.alphaThreshold = 128;
            sub->pixels = ColorQuantizer::quantizeImage(fullRgba, opt).frame.pixels;
        } else {
            sub->pixels = ColorQuantizer::remapPixels(
                *sub, before.palette, newPal, after.texFormat, dither);
        }
    }

    CustomOverlayMap emptyOverlays;
    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), m_currentFrame, std::move(emptyOverlays),
        ReplaceSpriteStateCommand::Scope::Full,
        actionText));
}

void SpriteDocument::updateSpriteMetadata(SpriteType type,
                                          SpriteTexFormat texFormat,
                                          SpriteSyncType syncType,
                                          float boundingRadius,
                                          int32_t maxWidth,
                                          int32_t maxHeight,
                                          float beamLength,
                                          const QString& actionText) {
    SpriteData before = m_sprite;
    SpriteData after = m_sprite;
    after.type = type;
    after.texFormat = texFormat;
    after.syncType = syncType;
    after.boundingRadius = boundingRadius;
    after.maxWidth = maxWidth;
    after.maxHeight = maxHeight;
    after.beamLength = beamLength;

    if (before == after) return;

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame,
        std::move(after), m_currentFrame,
        ReplaceSpriteStateCommand::Scope::MetadataOnly,
        actionText));
}

void SpriteDocument::updateFrameProperties(int flatIndex,
                                           int32_t originX,
                                           int32_t originY,
                                           float interval,
                                           const QString& actionText) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    const auto& cur = m_sprite.frames[ei].subFrames[si];
    const bool isGroup = m_sprite.frames[ei].isGroup();
    const float previousEnd = (isGroup && si > 0)
        ? m_sprite.frames[ei].subFrames[si - 1].interval
        : 0.0f;
    const float currentDuration = isGroup ? cur.interval - previousEnd : cur.interval;
    const float newDuration = std::max(0.001f, interval);
    if (cur.originX == originX && cur.originY == originY && qFuzzyCompare(currentDuration, newDuration)) {
        return;
    }

    SpriteData before = m_sprite;
    SpriteData after = m_sprite;
    auto& group = after.frames[ei];
    auto& target = group.subFrames[si];
    target.originX = originX;
    target.originY = originY;
    target.interval = previousEnd + newDuration;
    if (isGroup) {
        const float delta = newDuration - currentDuration;
        for (size_t i = static_cast<size_t>(si + 1); i < group.subFrames.size(); ++i) {
            group.subFrames[i].interval += delta;
        }
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame,
        std::move(after), m_currentFrame,
        ReplaceSpriteStateCommand::Scope::MetadataOnly,
        actionText));
}

void SpriteDocument::addEmptyFrame(int insertAfterFlatIndex) {
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;

    const SpriteSubFrame* ref = currentFrame();
    const int w = ref ? ref->width : std::max(1, after.maxWidth);
    const int h = ref ? ref->height : std::max(1, after.maxHeight);

    SpriteSubFrame sub;
    sub.width = w;
    sub.height = h;
    sub.originX = ref ? ref->originX : -(w / 2);
    sub.originY = ref ? ref->originY : (h / 2);
    sub.interval = ref ? after.displayFrameDuration(m_currentFrame) : 0.1f;
    const uint8_t fillIdx = (after.texFormat == SpriteTexFormat::AlphaTest) ? 255 : 0;
    sub.pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h), fillIdx);

    SpriteFrameEntry newEntry;
    newEntry.type = SpriteFrameType::Single;
    newEntry.subFrames.push_back(std::move(sub));

    int insertEntryIdx = static_cast<int>(after.frames.size());
    int targetFlat = frameCount();
    if (insertAfterFlatIndex >= 0) {
        int ei = 0, si = 0;
        if (after.locateFlatFrame(insertAfterFlatIndex, ei, si)) {
            insertEntryIdx = ei + 1;
            targetFlat = insertAfterFlatIndex + 1;
        }
    }

    after.frames.insert(after.frames.begin() + insertEntryIdx, std::move(newEntry));
    after.recalculateBounds();

    CustomOverlayMap afterOv;
    for (const auto& [idx, img] : beforeOv) {
        afterOv[(idx >= targetFlat) ? (idx + 1) : idx] = img;
    }

    const int totalFrames = after.totalDisplayFrames();
    const int nextFrame = totalFrames > 0
        ? std::clamp(targetFlat, 0, totalFrames - 1)
        : 0;

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), nextFrame, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::FrameList,
        QStringLiteral("Add Frame")));
}

void SpriteDocument::duplicateFrame(int flatIndex) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;

    if (after.frames[ei].isGroup()) {
        const float duplicateDuration = after.displayFrameDuration(flatIndex);
        SpriteSubFrame copy = after.frames[ei].subFrames[si];
        copy.interval += duplicateDuration;
        after.frames[ei].subFrames.insert(after.frames[ei].subFrames.begin() + si + 1, std::move(copy));
        for (size_t i = static_cast<size_t>(si + 2); i < after.frames[ei].subFrames.size(); ++i) {
            after.frames[ei].subFrames[i].interval += duplicateDuration;
        }
    } else {
        SpriteFrameEntry copyEntry = after.frames[ei];
        after.frames.insert(after.frames.begin() + ei + 1, std::move(copyEntry));
    }
    after.recalculateBounds();

    CustomOverlayMap afterOv;
    for (const auto& [idx, img] : beforeOv) {
        if (idx > flatIndex) {
            afterOv[idx + 1] = img;
        } else {
            afterOv[idx] = img;
            if (idx == flatIndex) {
                afterOv[flatIndex + 1] = img;
            }
        }
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex + 1, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::FrameList,
        QStringLiteral("Duplicate Frame")));
}

void SpriteDocument::deleteFrames(const QList<int>& flatIndices) {
    if (frameCount() <= 1 || flatIndices.isEmpty()) return;

    std::set<int, std::greater<int>> sortedUnique;
    for (int idx : flatIndices) {
        if (idx >= 0 && idx < frameCount()) {
            sortedUnique.insert(idx);
        }
    }
    if (sortedUnique.empty() || static_cast<int>(sortedUnique.size()) >= frameCount()) {
        return; // Always keep at least 1 frame in a sprite
    }

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;

    for (int idx : sortedUnique) {
        int ei = 0, si = 0;
        if (after.locateFlatFrame(idx, ei, si)) {
            const float removedDuration = after.displayFrameDuration(idx);
            if (after.frames[ei].subFrames.size() > 1) {
                after.frames[ei].subFrames.erase(after.frames[ei].subFrames.begin() + si);
                for (size_t i = static_cast<size_t>(si); i < after.frames[ei].subFrames.size(); ++i) {
                    after.frames[ei].subFrames[i].interval -= removedDuration;
                }
            } else {
                after.frames.erase(after.frames.begin() + ei);
            }
        }
    }
    after.recalculateBounds();

    CustomOverlayMap afterOv;
    int newIdx = 0;
    for (int oldIdx = 0; oldIdx < before.totalDisplayFrames(); ++oldIdx) {
        if (sortedUnique.count(oldIdx)) continue;
        if (auto it = beforeOv.find(oldIdx); it != beforeOv.end()) {
            afterOv[newIdx] = it->second;
        }
        ++newIdx;
    }

    const int nextFrame = std::clamp(m_currentFrame, 0, after.totalDisplayFrames() - 1);
    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), nextFrame, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::FrameList,
        QStringLiteral("Delete Frame(s)")));
}

void SpriteDocument::moveFrame(int fromFlatIndex, int toFlatIndex) {
    if (fromFlatIndex == toFlatIndex) return;
    int fromEi = 0, fromSi = 0, toEi = 0, toSi = 0;
    if (!m_sprite.locateFlatFrame(fromFlatIndex, fromEi, fromSi) ||
        !m_sprite.locateFlatFrame(toFlatIndex, toEi, toSi)) {
        return;
    }

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;

    if (fromEi == toEi && after.frames[fromEi].isGroup()) {
        std::vector<float> durations;
        durations.reserve(after.frames[fromEi].subFrames.size());
        float previousEnd = 0.0f;
        for (const auto& sub : after.frames[fromEi].subFrames) {
            durations.push_back(sub.interval - previousEnd);
            previousEnd = sub.interval;
        }
        auto& subs = after.frames[fromEi].subFrames;
        SpriteSubFrame moved = std::move(subs[fromSi]);
        const float movedDuration = durations[static_cast<size_t>(fromSi)];
        subs.erase(subs.begin() + fromSi);
        subs.insert(subs.begin() + toSi, std::move(moved));
        durations.erase(durations.begin() + fromSi);
        durations.insert(durations.begin() + toSi, movedDuration);
        float cumulative = 0.0f;
        for (size_t i = 0; i < subs.size(); ++i) {
            cumulative += durations[i];
            subs[i].interval = cumulative;
        }
    } else if (!after.frames[fromEi].isGroup() && !after.frames[toEi].isGroup()) {
        SpriteFrameEntry moved = std::move(after.frames[fromEi]);
        after.frames.erase(after.frames.begin() + fromEi);
        after.frames.insert(after.frames.begin() + toEi, std::move(moved));
    } else {
        SpriteSubFrame moved = after.frames[fromEi].subFrames[fromSi];
        moved.interval = before.displayFrameDuration(fromFlatIndex);
        if (after.frames[fromEi].subFrames.size() > 1) {
            after.frames[fromEi].subFrames.erase(after.frames[fromEi].subFrames.begin() + fromSi);
            for (size_t i = static_cast<size_t>(fromSi); i < after.frames[fromEi].subFrames.size(); ++i) {
                after.frames[fromEi].subFrames[i].interval -= moved.interval;
            }
        } else {
            after.frames.erase(after.frames.begin() + fromEi);
            if (fromEi < toEi) --toEi;
        }
        SpriteFrameEntry single;
        single.type = SpriteFrameType::Single;
        single.subFrames.push_back(std::move(moved));
        const int insertPos = std::clamp(toEi + (fromFlatIndex < toFlatIndex ? 1 : 0),
                                         0, static_cast<int>(after.frames.size()));
        after.frames.insert(after.frames.begin() + insertPos, std::move(single));
    }

    CustomOverlayMap afterOv;
    const int total = before.totalDisplayFrames();
    std::vector<int> order(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i) order[i] = i;
    const int movedVal = order[fromFlatIndex];
    order.erase(order.begin() + fromFlatIndex);
    order.insert(order.begin() + toFlatIndex, movedVal);
    for (int i = 0; i < total; ++i) {
        if (auto it = beforeOv.find(order[i]); it != beforeOv.end()) {
            afterOv[i] = it->second;
        }
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), toFlatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::FrameList,
        QStringLiteral("Reorder Frame")));
}

void SpriteDocument::insertImportedFrames(const std::vector<SpriteSubFrame>& frames,
                                          const std::array<RgbColor, 256>* optionalNewPalette,
                                          bool remapExisting,
                                          int insertAtFlatIndex,
                                          const QString& actionText) {
    if (frames.empty()) return;

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    if (optionalNewPalette) {
        if (remapExisting) {
            const int totalBefore = after.totalDisplayFrames();
            for (int i = 0; i < totalBefore; ++i) {
                SpriteSubFrame* sub = after.displayFrameAt(i);
                if (!sub) continue;
                if (auto it = afterOv.find(i); it != afterOv.end() && !it->second.isNull()) {
                    QImage full = renderFrameRgba(i, false);
                    QuantizeOptions opt;
                    opt.targetFormat = after.texFormat;
                    opt.useCustomPalette = true;
                    opt.customPalette = *optionalNewPalette;
                    sub->pixels = ColorQuantizer::quantizeImage(full, opt).frame.pixels;
                } else {
                    sub->pixels = ColorQuantizer::remapPixels(
                        *sub, before.palette, *optionalNewPalette, after.texFormat, DitherMode::None);
                }
            }
            afterOv.clear();
        }
        after.palette = *optionalNewPalette;
        after.paletteCount = 256;
    }

    int insertEntryIdx = static_cast<int>(after.frames.size());
    int targetFlat = after.totalDisplayFrames();
    if (insertAtFlatIndex >= 0 && insertAtFlatIndex < after.totalDisplayFrames()) {
        int ei = 0, si = 0;
        if (after.locateFlatFrame(insertAtFlatIndex, ei, si)) {
            insertEntryIdx = ei;
            targetFlat = insertAtFlatIndex;
        }
    }

    std::vector<SpriteFrameEntry> newEntries;
    newEntries.reserve(frames.size());
    for (const auto& f : frames) {
        SpriteFrameEntry entry;
        entry.type = SpriteFrameType::Single;
        entry.subFrames.push_back(f);
        newEntries.push_back(std::move(entry));
    }

    after.frames.insert(after.frames.begin() + insertEntryIdx,
                        std::make_move_iterator(newEntries.begin()),
                        std::make_move_iterator(newEntries.end()));
    after.recalculateBounds();

    CustomOverlayMap shiftedOv;
    const int addedCount = static_cast<int>(frames.size());
    for (const auto& [idx, img] : afterOv) {
        shiftedOv[(idx >= targetFlat) ? (idx + addedCount) : idx] = img;
    }

    const int totalFrames = after.totalDisplayFrames();
    const int nextFrame = totalFrames > 0
        ? std::clamp(targetFlat, 0, totalFrames - 1)
        : 0;

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this,
        std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), nextFrame, std::move(shiftedOv),
        ReplaceSpriteStateCommand::Scope::Full,
        actionText));
}

void SpriteDocument::flipFrameHorizontal(int flatIndex) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    auto& sub = after.frames[ei].subFrames[si];
    for (int y = 0; y < sub.height; ++y) {
        for (int x = 0; x < sub.width / 2; ++x) {
            const int rx = sub.width - 1 - x;
            std::swap(sub.pixels[static_cast<size_t>(y) * sub.width + x],
                      sub.pixels[static_cast<size_t>(y) * sub.width + rx]);
        }
    }
    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        it->second = it->second.mirrored(true, false);
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Flip Horizontal")));
}

void SpriteDocument::flipFrameVertical(int flatIndex) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    auto& sub = after.frames[ei].subFrames[si];
    for (int y = 0; y < sub.height / 2; ++y) {
        const int ry = sub.height - 1 - y;
        for (int x = 0; x < sub.width; ++x) {
            std::swap(sub.pixels[static_cast<size_t>(y) * sub.width + x],
                      sub.pixels[static_cast<size_t>(ry) * sub.width + x]);
        }
    }
    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        it->second = it->second.mirrored(false, true);
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Flip Vertical")));
}

void SpriteDocument::rotateFrame90CW(int flatIndex) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    auto& sub = after.frames[ei].subFrames[si];
    const int oldW = sub.width;
    const int oldH = sub.height;
    std::vector<uint8_t> rotated(static_cast<size_t>(oldW) * static_cast<size_t>(oldH));
    for (int y = 0; y < oldH; ++y) {
        for (int x = 0; x < oldW; ++x) {
            const int nx = oldH - 1 - y;
            const int ny = x;
            rotated[static_cast<size_t>(ny) * oldH + nx] = sub.pixelAt(x, y);
        }
    }
    sub.width = oldH;
    sub.height = oldW;
    sub.originX = -(sub.width / 2);
    sub.originY = sub.height / 2;
    sub.pixels = std::move(rotated);
    after.recalculateBounds();

    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        it->second = it->second.transformed(QTransform().rotate(90));
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Rotate 90° CW")));
}

void SpriteDocument::rotateFrame90CCW(int flatIndex) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    auto& sub = after.frames[ei].subFrames[si];
    const int oldW = sub.width;
    const int oldH = sub.height;
    std::vector<uint8_t> rotated(static_cast<size_t>(oldW) * static_cast<size_t>(oldH));
    for (int y = 0; y < oldH; ++y) {
        for (int x = 0; x < oldW; ++x) {
            const int nx = y;
            const int ny = oldW - 1 - x;
            rotated[static_cast<size_t>(ny) * oldH + nx] = sub.pixelAt(x, y);
        }
    }
    sub.width = oldH;
    sub.height = oldW;
    sub.originX = -(sub.width / 2);
    sub.originY = sub.height / 2;
    sub.pixels = std::move(rotated);
    after.recalculateBounds();

    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        it->second = it->second.transformed(QTransform().rotate(-90));
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Rotate 90° CCW")));
}

void SpriteDocument::rotateFrame180(int flatIndex) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    auto& sub = after.frames[ei].subFrames[si];
    std::reverse(sub.pixels.begin(), sub.pixels.end());

    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        it->second = it->second.transformed(QTransform().rotate(180));
    }

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Rotate 180°")));
}

void SpriteDocument::resizeFrameCanvas(int flatIndex, int newWidth, int newHeight,
                                       int anchorX, int anchorY, uint8_t fillIdx) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    newWidth = std::clamp(newWidth, 1, 4096);
    newHeight = std::clamp(newHeight, 1, 4096);

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;
    auto& sub = after.frames[ei].subFrames[si];

    std::vector<uint8_t> resized(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight), fillIdx);
    for (int y = 0; y < sub.height; ++y) {
        const int dy = y + anchorY;
        if (dy < 0 || dy >= newHeight) continue;
        for (int x = 0; x < sub.width; ++x) {
            const int dx = x + anchorX;
            if (dx < 0 || dx >= newWidth) continue;
            resized[static_cast<size_t>(dy) * newWidth + dx] = sub.pixelAt(x, y);
        }
    }

    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        QImage newOv(newWidth, newHeight, QImage::Format_RGBA8888);
        newOv.fill(Qt::transparent);
        QPainter p(&newOv);
        p.drawImage(anchorX, anchorY, it->second);
        it->second = std::move(newOv);
    }

    sub.width = newWidth;
    sub.height = newHeight;
    sub.pixels = std::move(resized);
    after.recalculateBounds();

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Resize Canvas")));
}

void SpriteDocument::scaleFrameImage(int flatIndex, int newWidth, int newHeight, bool smooth) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    newWidth = std::clamp(newWidth, 1, 4096);
    newHeight = std::clamp(newHeight, 1, 4096);

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;
    auto& sub = after.frames[ei].subFrames[si];

    const bool hasOv = afterOv.count(flatIndex) && overlayHasPixels(afterOv[flatIndex]);

    if (!smooth && !hasOv) {
        std::vector<uint8_t> scaled(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight), 0);
        for (int y = 0; y < newHeight; ++y) {
            const int sy = std::min(sub.height - 1, (y * sub.height) / newHeight);
            for (int x = 0; x < newWidth; ++x) {
                const int sx = std::min(sub.width - 1, (x * sub.width) / newWidth);
                scaled[static_cast<size_t>(y) * newWidth + x] = sub.pixelAt(sx, sy);
            }
        }
        sub.pixels = std::move(scaled);
    } else if (!smooth && hasOv) {
        std::vector<uint8_t> scaled(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight), 0);
        for (int y = 0; y < newHeight; ++y) {
            const int sy = std::min(sub.height - 1, (y * sub.height) / newHeight);
            for (int x = 0; x < newWidth; ++x) {
                const int sx = std::min(sub.width - 1, (x * sub.width) / newWidth);
                scaled[static_cast<size_t>(y) * newWidth + x] = sub.pixelAt(sx, sy);
            }
        }
        sub.pixels = std::move(scaled);
        afterOv[flatIndex] = afterOv[flatIndex].scaled(newWidth, newHeight, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    } else {
        QImage src = renderFrameRgba(flatIndex, false);
        QImage resizedImg = src.scaled(newWidth, newHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QuantizeOptions opt;
        opt.targetFormat = after.texFormat;
        opt.useCustomPalette = true;
        opt.customPalette = after.palette;
        opt.dither = DitherMode::None;
        sub.pixels = ColorQuantizer::quantizeImage(resizedImg, opt).frame.pixels;
        afterOv.erase(flatIndex);
    }

    sub.width = newWidth;
    sub.height = newHeight;
    sub.originX = -(newWidth / 2);
    sub.originY = newHeight / 2;
    after.recalculateBounds();

    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Resize Image")));
}

void SpriteDocument::cropFrameToRect(int flatIndex, const QRect& rect) {
    int ei = 0, si = 0;
    if (!m_sprite.locateFlatFrame(flatIndex, ei, si)) return;
    const auto& cur = m_sprite.frames[ei].subFrames[si];
    const QRect r = rect.intersected(QRect(0, 0, cur.width, cur.height));
    if (r.width() <= 0 || r.height() <= 0) return;

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;
    auto& sub = after.frames[ei].subFrames[si];

    std::vector<uint8_t> cropped(static_cast<size_t>(r.width()) * static_cast<size_t>(r.height()));
    for (int y = 0; y < r.height(); ++y) {
        for (int x = 0; x < r.width(); ++x) {
            cropped[static_cast<size_t>(y) * r.width() + x] = sub.pixelAt(r.x() + x, r.y() + y);
        }
    }

    if (auto it = afterOv.find(flatIndex); it != afterOv.end() && !it->second.isNull()) {
        it->second = it->second.copy(r);
        pruneEmptyOverlays(afterOv);
    }

    sub.originX += r.x();
    sub.originY -= r.y();
    sub.width = r.width();
    sub.height = r.height();
    sub.pixels = std::move(cropped);
    after.recalculateBounds();

    clearSelection();
    m_undoStack.push(new ReplaceSpriteStateCommand(
        this, std::move(before), m_currentFrame, std::move(beforeOv),
        std::move(after), flatIndex, std::move(afterOv),
        ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry, QStringLiteral("Crop Frame")));
}

void SpriteDocument::clearSelectionPixels() {
    SpriteSubFrame* sub = currentFrameMutable();
    if (!sub || m_selectionRect.isNull()) return;
    const QRect r = m_selectionRect.intersected(QRect(0, 0, sub->width, sub->height));
    if (r.isEmpty()) return;

    std::vector<uint8_t> oldPixels = sub->pixels;
    std::vector<uint8_t> newPixels = sub->pixels;
    QImage oldOv = customOverlayAt(m_currentFrame);
    QImage newOv = oldOv;
    const bool isAlpha = (m_sprite.texFormat == SpriteTexFormat::AlphaTest);
    const uint8_t eraseIdx = isAlpha ? 255 : m_secondaryColor;
    const bool customBg = (!isAlpha && m_customSecondaryColor.has_value());
    if (customBg && newOv.isNull()) {
        newOv = QImage(sub->width, sub->height, QImage::Format_RGBA8888);
        newOv.fill(Qt::transparent);
    }

    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            newPixels[static_cast<size_t>(y) * sub->width + x] = eraseIdx;
            if (!newOv.isNull()) {
                if (customBg) {
                    newOv.setPixelColor(x, y, QColor(m_customSecondaryColor->r,
                                                     m_customSecondaryColor->g,
                                                     m_customSecondaryColor->b, 255));
                } else {
                    newOv.setPixelColor(x, y, QColor(0, 0, 0, 0));
                }
            }
        }
    }
    if (!overlayHasPixels(newOv)) newOv = QImage();
    commitFramePixels(m_currentFrame, std::move(oldPixels), std::move(newPixels),
                      std::move(oldOv), std::move(newOv), QStringLiteral("Clear Selection"));
}

SpriteDocument::IndexedClipboardData SpriteDocument::copySelection() const {
    IndexedClipboardData clip;
    const SpriteSubFrame* sub = currentFrame();
    if (!sub) return clip;

    QRect r = m_selectionRect.isNull()
        ? QRect(0, 0, sub->width, sub->height)
        : m_selectionRect.intersected(QRect(0, 0, sub->width, sub->height));
    if (r.isEmpty()) return clip;

    clip.valid = true;
    clip.width = r.width();
    clip.height = r.height();
    clip.palette = m_sprite.palette;
    const QImage overlay = customOverlayAt(m_currentFrame);
    if (!overlay.isNull() && overlay.size() == QSize(sub->width, sub->height)) {
        clip.customOverlay = overlay.copy(r).convertToFormat(QImage::Format_RGBA8888);
    }
    clip.pixels.resize(static_cast<size_t>(clip.width) * static_cast<size_t>(clip.height));
    for (int y = 0; y < clip.height; ++y) {
        for (int x = 0; x < clip.width; ++x) {
            clip.pixels[static_cast<size_t>(y) * clip.width + x] = sub->pixelAt(r.x() + x, r.y() + y);
        }
    }
    return clip;
}

SpriteDocument::IndexedClipboardData SpriteDocument::cutSelection() {
    IndexedClipboardData clip = copySelection();
    if (!clip.valid) return clip;

    const SpriteSubFrame* sub = currentFrame();
    QRect r = m_selectionRect.isNull()
        ? QRect(0, 0, sub->width, sub->height)
        : m_selectionRect.intersected(QRect(0, 0, sub->width, sub->height));

    std::vector<uint8_t> oldPixels = sub->pixels;
    std::vector<uint8_t> newPixels = sub->pixels;
    QImage oldOv = customOverlayAt(m_currentFrame);
    QImage newOv = oldOv;
    const bool isAlpha = (m_sprite.texFormat == SpriteTexFormat::AlphaTest);
    const uint8_t eraseIdx = isAlpha ? 255 : m_secondaryColor;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            newPixels[static_cast<size_t>(y) * sub->width + x] = eraseIdx;
            if (!newOv.isNull()) {
                newOv.setPixelColor(x, y, QColor(0, 0, 0, 0));
            }
        }
    }
    if (!overlayHasPixels(newOv)) newOv = QImage();
    commitFramePixels(m_currentFrame, std::move(oldPixels), std::move(newPixels),
                      std::move(oldOv), std::move(newOv), QStringLiteral("Cut"));
    return clip;
}

void SpriteDocument::pastePixels(const IndexedClipboardData& clip, int dstX, int dstY) {
    if (!clip.valid) return;
    const SpriteSubFrame* sub = currentFrame();
    if (!sub) return;

    std::vector<uint8_t> oldPixels = sub->pixels;
    std::vector<uint8_t> newPixels = sub->pixels;
    QImage oldOv = customOverlayAt(m_currentFrame);
    QImage newOv = oldOv;

    const bool remapNeeded = (clip.palette != m_sprite.palette);
    const bool isAlpha = (m_sprite.texFormat == SpriteTexFormat::AlphaTest);
    const bool hasClipOverlay = !clip.customOverlay.isNull() &&
                                clip.customOverlay.size() == QSize(clip.width, clip.height);
    const QImage clipOverlay = hasClipOverlay
        ? clip.customOverlay.convertToFormat(QImage::Format_RGBA8888)
        : QImage();
    if (hasClipOverlay && overlayHasPixels(clipOverlay) && newOv.isNull()) {
        newOv = QImage(sub->width, sub->height, QImage::Format_RGBA8888);
        newOv.fill(Qt::transparent);
    }

    for (int y = 0; y < clip.height; ++y) {
        const int ty = dstY + y;
        if (ty < 0 || ty >= sub->height) continue;
        for (int x = 0; x < clip.width; ++x) {
            const int tx = dstX + x;
            if (tx < 0 || tx >= sub->width) continue;
            uint8_t srcIdx = clip.pixels[static_cast<size_t>(y) * clip.width + x];
            const QColor overlayColor = hasClipOverlay ? clipOverlay.pixelColor(x, y) : QColor();
            const bool hasCustomPixel = overlayColor.isValid() && overlayColor.alpha() > 0;
            if (isAlpha && srcIdx == 255 && !hasCustomPixel) {
                continue;
            }
            if (remapNeeded && m_sprite.texFormat != SpriteTexFormat::IndexAlpha) {
                srcIdx = PaletteUtils::findNearestColor(
                    clip.palette[srcIdx], m_sprite.palette, isAlpha ? 255 : 256, isAlpha ? 255 : -1);
            }
            newPixels[static_cast<size_t>(ty) * sub->width + tx] = srcIdx;
            if (!newOv.isNull()) {
                newOv.setPixelColor(tx, ty, hasCustomPixel
                    ? overlayColor
                    : QColor(0, 0, 0, 0));
            }
        }
    }
    if (!overlayHasPixels(newOv)) newOv = QImage();

    commitFramePixels(m_currentFrame, std::move(oldPixels), std::move(newPixels),
                      std::move(oldOv), std::move(newOv), QStringLiteral("Paste"));
    setSelectionRect(QRect(dstX, dstY, clip.width, clip.height));
}

void SpriteDocument::applyFramePixelsDirect(int flatIndex, const std::vector<uint8_t>& pixels) {
    if (SpriteSubFrame* sub = m_sprite.displayFrameAt(flatIndex)) {
        if (sub->pixels.size() == pixels.size()) {
            sub->pixels = pixels;
            emit framePixelsChanged(flatIndex);
        }
    }
}

void SpriteDocument::applyFramePixelsAndOverlayDirect(int flatIndex,
                                                     const std::vector<uint8_t>& pixels,
                                                     const QImage& overlay) {
    if (SpriteSubFrame* sub = m_sprite.displayFrameAt(flatIndex)) {
        if (sub->pixels.size() == pixels.size()) {
            sub->pixels = pixels;
            if (overlayHasPixels(overlay)) {
                m_customOverlays[flatIndex] = overlay;
            } else {
                m_customOverlays.erase(flatIndex);
            }
            emit framePixelsChanged(flatIndex);
        }
    }
}

void SpriteDocument::applyPaletteColorDirect(int index, RgbColor color) {
    if (index >= 0 && index < 256) {
        m_sprite.palette[index] = color;
        refreshActiveColorBindings();
        emit paletteChanged();
    }
}

void SpriteDocument::applySpriteSnapshotDirect(const SpriteData& data,
                                               int frameIndex,
                                               ReplaceSpriteStateCommand::Scope scope) {
    applySpriteSnapshotDirect(data, frameIndex, m_customOverlays, scope);
}

void SpriteDocument::applySpriteSnapshotDirect(const SpriteData& data,
                                               int frameIndex,
                                               const CustomOverlayMap& overlays,
                                               ReplaceSpriteStateCommand::Scope scope) {
    m_sprite = data;
    m_customOverlays = overlays;
    pruneEmptyOverlays(m_customOverlays);

    const int total = frameCount();
    m_currentFrame = (total > 0) ? std::clamp(frameIndex, 0, total - 1) : 0;
    m_selectedFrames = {m_currentFrame};
    clearSelection();
    refreshActiveColorBindings();

    switch (scope) {
        case ReplaceSpriteStateCommand::Scope::MetadataOnly:
            emit metadataChanged();
            emit framePixelsChanged(m_currentFrame);
            break;
        case ReplaceSpriteStateCommand::Scope::PaletteOnly:
            emit paletteChanged();
            break;
        case ReplaceSpriteStateCommand::Scope::FrameList:
            emit frameListChanged();
            emit currentFrameChanged(m_currentFrame);
            emit selectedFramesChanged(m_selectedFrames);
            emit metadataChanged();
            break;
        case ReplaceSpriteStateCommand::Scope::CurrentFrameGeometry:
            emit framePixelsChanged(m_currentFrame);
            emit frameListChanged();
            emit metadataChanged();
            break;
        case ReplaceSpriteStateCommand::Scope::Full:
            emit paletteChanged();
            emit frameListChanged();
            emit metadataChanged();
            emit currentFrameChanged(m_currentFrame);
            emit selectedFramesChanged(m_selectedFrames);
            break;
    }
}

bool SpriteDocument::ensurePaletteCoversCustomColorsForSave(QString* errorMessage) {
    if (!hasAnyCustomOverlays()) return true;
    if (m_sprite.texFormat == SpriteTexFormat::IndexAlpha) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Cannot save custom RGB overlay pixels in SPR_INDEXALPHA: this format stores one tint color and per-pixel alpha, not per-pixel RGB. Convert the sprite to another texture format before saving.");
        }
        return false;
    }

    SpriteData before = m_sprite;
    CustomOverlayMap beforeOv = m_customOverlays;
    SpriteData after = m_sprite;
    CustomOverlayMap afterOv = m_customOverlays;

    const bool isAlpha = (after.texFormat == SpriteTexFormat::AlphaTest);
    const int limit = isAlpha ? 255 : 256;
    const int total = after.totalDisplayFrames();

    // 1. Resolve any overlay pixels whose colors already exist in the current palette
    for (int f = 0; f < total; ++f) {
        auto it = afterOv.find(f);
        if (it == afterOv.end() || it->second.isNull()) continue;
        SpriteSubFrame* sub = after.displayFrameAt(f);
        if (!sub) continue;

        QImage& ov = it->second;
        if (ov.format() != QImage::Format_RGBA8888) ov = ov.convertToFormat(QImage::Format_RGBA8888);
        for (int y = 0; y < sub->height && y < ov.height(); ++y) {
            uint8_t* line = ov.scanLine(y);
            for (int x = 0; x < sub->width && x < ov.width(); ++x) {
                if (line[x * 4 + 3] == 0) continue;
                const RgbColor c{line[x * 4 + 0], line[x * 4 + 1], line[x * 4 + 2]};
                const int exact = findExactPaletteIndex(c, after.palette, after.texFormat);
                if (exact >= 0) {
                    sub->setPixel(x, y, static_cast<uint8_t>(exact));
                    line[x * 4 + 3] = 0;
                }
            }
        }
    }
    pruneEmptyOverlays(afterOv);

    if (afterOv.empty()) {
        m_undoStack.push(new ReplaceSpriteStateCommand(
            this, std::move(before), m_currentFrame, std::move(beforeOv),
            std::move(after), m_currentFrame, CustomOverlayMap{},
            ReplaceSpriteStateCommand::Scope::Full,
            QStringLiteral("Resolve Custom Colors")));
        return true;
    }

    // 2. Collect remaining missing colors & track non-overlay pixel index usage
    std::vector<uint32_t> missingKeys;
    std::set<uint32_t> missingSet;
    std::array<bool, 256> usedIndices{};

    for (int f = 0; f < total; ++f) {
        const SpriteSubFrame* sub = after.displayFrameAt(f);
        if (!sub) continue;
        const auto ovIt = afterOv.find(f);
        const QImage* ov = (ovIt != afterOv.end() && !ovIt->second.isNull()) ? &ovIt->second : nullptr;

        for (int y = 0; y < sub->height; ++y) {
            const uint8_t* ovLine = (ov && y < ov->height()) ? ov->constScanLine(y) : nullptr;
            for (int x = 0; x < sub->width; ++x) {
                if (ovLine && x < ov->width() && ovLine[x * 4 + 3] > 0) {
                    const RgbColor c{ovLine[x * 4 + 0], ovLine[x * 4 + 1], ovLine[x * 4 + 2]};
                    const uint32_t key = packRgb(c);
                    if (missingSet.insert(key).second) {
                        missingKeys.push_back(key);
                    }
                } else {
                    usedIndices[sub->pixelAt(x, y)] = true;
                }
            }
        }
    }

    // Gather unused slots first (from high to low so classic 0..15 stay intact when possible),
    // then duplicate slots (remapping pixels to canonical copy).
    std::vector<int> freeSlots;
    for (int i = limit - 1; i >= 0; --i) {
        if (!usedIndices[i]) {
            freeSlots.push_back(i);
        }
    }

    if (freeSlots.size() < missingKeys.size()) {
        std::unordered_map<uint32_t, int> canonicalSlot;
        std::vector<int> duplicateSlots;
        for (int i = 0; i < limit; ++i) {
            if (!usedIndices[i]) continue;
            const uint32_t key = packRgb(after.palette[i]);
            auto [it, inserted] = canonicalSlot.emplace(key, i);
            if (!inserted) {
                duplicateSlots.push_back(i);
                // Remap non-overlay pixels from duplicate slot i -> canonical slot it->second
                const uint8_t canon = static_cast<uint8_t>(it->second);
                for (int f = 0; f < total; ++f) {
                    SpriteSubFrame* sub = after.displayFrameAt(f);
                    if (!sub) continue;
                    for (uint8_t& px : sub->pixels) {
                        if (px == static_cast<uint8_t>(i)) px = canon;
                    }
                }
            }
        }
        for (int s : duplicateSlots) {
            freeSlots.push_back(s);
        }
    }

    if (freeSlots.size() >= missingKeys.size()) {
        std::unordered_map<uint32_t, uint8_t> assigned;
        for (size_t k = 0; k < missingKeys.size(); ++k) {
            const uint8_t slot = static_cast<uint8_t>(freeSlots[k]);
            after.palette[slot] = unpackRgb(missingKeys[k]);
            after.paletteCount = 256;
            assigned[missingKeys[k]] = slot;
        }
        for (int f = 0; f < total; ++f) {
            auto it = afterOv.find(f);
            if (it == afterOv.end() || it->second.isNull()) continue;
            SpriteSubFrame* sub = after.displayFrameAt(f);
            if (!sub) continue;
            const QImage& ov = it->second;
            for (int y = 0; y < sub->height && y < ov.height(); ++y) {
                const uint8_t* line = ov.constScanLine(y);
                for (int x = 0; x < sub->width && x < ov.width(); ++x) {
                    if (line[x * 4 + 3] == 0) continue;
                    const RgbColor c{line[x * 4 + 0], line[x * 4 + 1], line[x * 4 + 2]};
                    const auto ait = assigned.find(packRgb(c));
                    if (ait != assigned.end()) {
                        sub->setPixel(x, y, ait->second);
                    }
                }
            }
        }
        m_undoStack.push(new ReplaceSpriteStateCommand(
            this, std::move(before), m_currentFrame, std::move(beforeOv),
            std::move(after), m_currentFrame, CustomOverlayMap{},
            ReplaceSpriteStateCommand::Scope::Full,
            QStringLiteral("Update Palette with Custom Colors")));
        return true;
    }

    // 3. All 255/256 unique slots are actively used in the sprite: regenerate optimal palette
    //    pinning all newly drawn custom colors so the saved sprite contains the needed palette.
    regeneratePaletteFromContent(true, DitherMode::None, QStringLiteral("Regenerate Palette for Save"));
    return true;
}

bool SpriteDocument::saveToFile(const QString& filePath, QString* errorMessage) {
    if (!ensurePaletteCoversCustomColorsForSave(errorMessage)) return false;
    if (!SprWriter::writeToFile(m_sprite, filePath, errorMessage)) {
        return false;
    }
    setFilePath(filePath);
    markClean();
    return true;
}

bool SpriteDocument::reloadFromFile(QString* errorMessage) {
    if (m_filePath.isEmpty()) {
        if (errorMessage) *errorMessage = QStringLiteral("No file associated with this document.");
        return false;
    }
    SprReadResult res = SprReader::readFromFile(m_filePath);
    if (!res.ok) {
        if (errorMessage) *errorMessage = res.errorMessage;
        return false;
    }
    m_undoStack.clear();
    m_sprite = std::move(res.sprite);
    m_customOverlays.clear();
    m_customPrimaryColor.reset();
    m_customSecondaryColor.reset();
    m_currentFrame = 0;
    m_selectedFrames = {0};
    clearSelection();
    markClean();

    emit paletteChanged();
    emit frameListChanged();
    emit metadataChanged();
    emit currentFrameChanged(0);
    emit selectedFramesChanged(m_selectedFrames);
    emit activeColorsChanged(m_primaryColor, m_secondaryColor);
    return true;
}

} // namespace gss
