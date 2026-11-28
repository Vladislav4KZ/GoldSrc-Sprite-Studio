#pragma once

#include "SprTypes.h"

#include <QByteArray>
#include <array>
#include <cstdint>
#include <vector>

namespace gss {

struct SpriteSubFrame {
    int32_t originX = 0;
    int32_t originY = 0;
    int32_t width = 0;
    int32_t height = 0;
    float interval = 0.1f; // Used when part of a SPR_GROUP (default 0.1s = 10 FPS)
    std::vector<uint8_t> pixels; // width * height palette indices

    bool isValid() const {
        return width > 0 && height > 0 &&
               pixels.size() == static_cast<size_t>(width) * static_cast<size_t>(height);
    }

    uint8_t pixelAt(int x, int y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) {
            return 0;
        }
        return pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
    }

    void setPixel(int x, int y, uint8_t index) {
        if (x < 0 || y < 0 || x >= width || y >= height) {
            return;
        }
        pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] = index;
    }

    bool operator==(const SpriteSubFrame& other) const = default;
};

struct SpriteFrameEntry {
    SpriteFrameType type = SpriteFrameType::Single;
    // For Single: subFrames.size() == 1.
    // For Group: subFrames holds each grouped sub-frame with its interval.
    std::vector<SpriteSubFrame> subFrames;

    bool isGroup() const { return type == SpriteFrameType::Group; }

    const SpriteSubFrame& primary() const { return subFrames.front(); }
    SpriteSubFrame& primary() { return subFrames.front(); }

    bool operator==(const SpriteFrameEntry& other) const = default;
};

struct SpriteData {
    static constexpr uint32_t kMaxPaletteSize = 256;
    static constexpr int32_t kSprVersion = 2;

    SpriteType type = SpriteType::VpParallel;
    SpriteTexFormat texFormat = SpriteTexFormat::Normal;
    SpriteSyncType syncType = SpriteSyncType::Sync;
    float boundingRadius = 0.0f;
    int32_t maxWidth = 0;
    int32_t maxHeight = 0;
    float beamLength = 0.0f;

    // Preserves the exact palette count stored in the .spr file (typically 256).
    uint16_t paletteCount = 256;
    std::array<RgbColor, kMaxPaletteSize> palette{};

    // Opaque bytes after the final frame payload; retained for lossless round trips.
    QByteArray trailingData;
    std::vector<SpriteFrameEntry> frames;

    // Flattened frame count (useful for timeline / frame browser when groups exist)
    int totalDisplayFrames() const;
    // Access display frame by flat index (0..totalDisplayFrames()-1)
    const SpriteSubFrame* displayFrameAt(int flatIndex) const;
    SpriteSubFrame* displayFrameAt(int flatIndex);
    // SPR_GROUP stores cumulative end times; this returns the duration of one display frame.
    float displayFrameDuration(int flatIndex) const;

    // Locate (entryIndex, subIndex) for a flat index
    bool locateFlatFrame(int flatIndex, int& outEntryIndex, int& outSubIndex) const;

    // Recomputes maxWidth, maxHeight, and boundingRadius from all frames
    void recalculateBounds();

    // Creates a default 1-frame empty sprite with default GoldSrc-friendly palette
    static SpriteData createEmpty(int width = 64, int height = 64,
                                  SpriteTexFormat fmt = SpriteTexFormat::AlphaTest,
                                  SpriteType type = SpriteType::VpParallel);

    bool operator==(const SpriteData& other) const = default;
};

} // namespace gss
