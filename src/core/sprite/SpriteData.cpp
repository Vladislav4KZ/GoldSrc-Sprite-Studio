#include "SpriteData.h"
#include "../palette/PaletteUtils.h"

#include <algorithm>
#include <cmath>

namespace gss {

int SpriteData::totalDisplayFrames() const {
    int count = 0;
    for (const auto& entry : frames) {
        count += static_cast<int>(entry.subFrames.size());
    }
    return count;
}

bool SpriteData::locateFlatFrame(int flatIndex, int& outEntryIndex, int& outSubIndex) const {
    if (flatIndex < 0) {
        return false;
    }
    int cursor = 0;
    for (int i = 0; i < static_cast<int>(frames.size()); ++i) {
        const int subCount = static_cast<int>(frames[i].subFrames.size());
        if (flatIndex < cursor + subCount) {
            outEntryIndex = i;
            outSubIndex = flatIndex - cursor;
            return true;
        }
        cursor += subCount;
    }
    return false;
}

const SpriteSubFrame* SpriteData::displayFrameAt(int flatIndex) const {
    int ei = 0;
    int si = 0;
    if (!locateFlatFrame(flatIndex, ei, si)) {
        return nullptr;
    }
    return &frames[ei].subFrames[si];
}

SpriteSubFrame* SpriteData::displayFrameAt(int flatIndex) {
    int ei = 0;
    int si = 0;
    if (!locateFlatFrame(flatIndex, ei, si)) {
        return nullptr;
    }
    return &frames[ei].subFrames[si];
}

float SpriteData::displayFrameDuration(int flatIndex) const {
    int entryIndex = 0;
    int subIndex = 0;
    if (!locateFlatFrame(flatIndex, entryIndex, subIndex)) {
        return 0.0f;
    }

    const SpriteFrameEntry& entry = frames[entryIndex];
    const float endTime = entry.subFrames[subIndex].interval;
    if (!entry.isGroup()) {
        return endTime;
    }
    const float startTime = (subIndex > 0) ? entry.subFrames[subIndex - 1].interval : 0.0f;
    return endTime - startTime;
}

void SpriteData::recalculateBounds() {
    int32_t mw = 0;
    int32_t mh = 0;
    double maxRadiusSq = 0.0;

    for (const auto& entry : frames) {
        for (const auto& sub : entry.subFrames) {
            mw = std::max(mw, sub.width);
            mh = std::max(mh, sub.height);

            // In GoldSrc (sprgen / Mod_LoadSpriteModel), bounding radius is half-diagonal
            // of the largest extents around the origin.
            const double left = static_cast<double>(sub.originX);
            const double right = static_cast<double>(sub.originX) + sub.width;
            const double top = static_cast<double>(sub.originY);
            const double bottom = static_cast<double>(sub.originY) - sub.height;
            const double maxX = std::max(std::abs(left), std::abs(right));
            const double maxY = std::max(std::abs(top), std::abs(bottom));
            maxRadiusSq = std::max(maxRadiusSq, maxX * maxX + maxY * maxY);
        }
    }

    maxWidth = mw;
    maxHeight = mh;
    boundingRadius = static_cast<float>(std::sqrt(maxRadiusSq));
}

SpriteData SpriteData::createEmpty(int width, int height,
                                   SpriteTexFormat fmt,
                                   SpriteType spriteType) {
    SpriteData data;
    data.type = spriteType;
    data.texFormat = fmt;
    data.syncType = SpriteSyncType::Sync;
    data.beamLength = 0.0f;
    data.paletteCount = 256;
    data.palette = PaletteUtils::createDefaultPalette();

    if (fmt == SpriteTexFormat::AlphaTest) {
        // Conventional GoldSrc transparent blue key at index 255
        data.palette[255] = RgbColor{0, 0, 255};
    } else if (fmt == SpriteTexFormat::IndexAlpha) {
        // Default white tint at index 255 for IndexAlpha
        data.palette[255] = RgbColor{255, 255, 255};
    }

    SpriteSubFrame sub;
    sub.width = std::clamp(width, 1, 4096);
    sub.height = std::clamp(height, 1, 4096);
    sub.originX = -(sub.width / 2);
    sub.originY = sub.height / 2;
    sub.interval = 0.1f;

    const uint8_t fillIndex = (fmt == SpriteTexFormat::AlphaTest) ? 255 : 0;
    sub.pixels.assign(static_cast<size_t>(sub.width) * static_cast<size_t>(sub.height), fillIndex);

    SpriteFrameEntry entry;
    entry.type = SpriteFrameType::Single;
    entry.subFrames.push_back(std::move(sub));
    data.frames.push_back(std::move(entry));
    data.recalculateBounds();
    return data;
}

} // namespace gss
