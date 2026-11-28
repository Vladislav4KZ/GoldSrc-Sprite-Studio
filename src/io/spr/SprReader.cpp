#include "SprReader.h"
#include "BinaryStream.h"

#include <QFile>
#include <cmath>

namespace gss {

namespace {

constexpr int32_t kMaxFramesLimit = 10000;
constexpr int32_t kMaxDimensionLimit = 8192;
constexpr int32_t kMaxSubFramesLimit = 4096;

bool readSingleSubFrame(BinaryReader& reader,
                        int frameIndex,
                        int subIndex,
                        SpriteSubFrame& outSub,
                        QString& errorOut) {
    if (!reader.readI32LE(outSub.originX) ||
        !reader.readI32LE(outSub.originY) ||
        !reader.readI32LE(outSub.width) ||
        !reader.readI32LE(outSub.height)) {
        errorOut = QStringLiteral("Unexpected end of file while reading frame %1 (sub-frame %2) header.")
                       .arg(frameIndex)
                       .arg(subIndex);
        return false;
    }

    if (outSub.width <= 0 || outSub.height <= 0 ||
        outSub.width > kMaxDimensionLimit || outSub.height > kMaxDimensionLimit) {
        errorOut = QStringLiteral("Invalid frame %1 (sub-frame %2) dimensions: %3x%4.")
                       .arg(frameIndex)
                       .arg(subIndex)
                       .arg(outSub.width)
                       .arg(outSub.height);
        return false;
    }

    const uint64_t pixelCount = static_cast<uint64_t>(outSub.width) * static_cast<uint64_t>(outSub.height);
    if (pixelCount > static_cast<uint64_t>(reader.remaining())) {
        errorOut = QStringLiteral("Truncated pixel data in frame %1 (sub-frame %2): expected %3 bytes, only %4 bytes available.")
                       .arg(frameIndex)
                       .arg(subIndex)
                       .arg(pixelCount)
                       .arg(reader.remaining());
        return false;
    }

    outSub.pixels.resize(static_cast<size_t>(pixelCount));
    if (!reader.readBytes(outSub.pixels.data(), static_cast<qsizetype>(pixelCount))) {
        errorOut = QStringLiteral("Failed to read pixel bytes for frame %1.").arg(frameIndex);
        return false;
    }
    return true;
}

} // namespace

SprReadResult SprReader::readFromBytes(const QByteArray& bytes) {
    SprReadResult res;

    // GoldSrc SPR v2 header = 40 bytes + 2 bytes palette count = 42 bytes minimum
    if (bytes.size() < 42) {
        res.errorMessage = QStringLiteral("File is too small (%1 bytes) to be a valid GoldSrc SPR file.").arg(bytes.size());
        return res;
    }

    BinaryReader reader(bytes);

    char magic[4] = {};
    if (!reader.readBytes(magic, 4) ||
        magic[0] != 'I' || magic[1] != 'D' || magic[2] != 'S' || magic[3] != 'P') {
        res.errorMessage = QStringLiteral("Invalid SPR magic signature (expected 'IDSP').");
        return res;
    }

    int32_t version = 0;
    if (!reader.readI32LE(version)) {
        res.errorMessage = QStringLiteral("Failed to read SPR format version.");
        return res;
    }
    if (version != SpriteData::kSprVersion) {
        if (version == 1) {
            res.errorMessage = QStringLiteral("Unsupported SPR version 1 (Quake 1 format). GoldSrc Sprite Studio requires Half-Life GoldSrc SPR version 2.");
        } else {
            res.errorMessage = QStringLiteral("Unsupported SPR format version: %1 (expected version 2).").arg(version);
        }
        return res;
    }

    int32_t rawType = 0;
    int32_t rawTexFormat = 0;
    float boundingRadius = 0.0f;
    int32_t maxWidth = 0;
    int32_t maxHeight = 0;
    int32_t numFrames = 0;
    float beamLength = 0.0f;
    int32_t rawSyncType = 0;

    if (!reader.readI32LE(rawType) ||
        !reader.readI32LE(rawTexFormat) ||
        !reader.readF32LE(boundingRadius) ||
        !reader.readI32LE(maxWidth) ||
        !reader.readI32LE(maxHeight) ||
        !reader.readI32LE(numFrames) ||
        !reader.readF32LE(beamLength) ||
        !reader.readI32LE(rawSyncType)) {
        res.errorMessage = QStringLiteral("Truncated GoldSrc SPR header.");
        return res;
    }

    if (!isValidSpriteType(rawType)) {
        res.errorMessage = QStringLiteral("Invalid sprite orientation type value: %1.").arg(rawType);
        return res;
    }
    if (!isValidTexFormat(rawTexFormat)) {
        res.errorMessage = QStringLiteral("Invalid sprite texture format value: %1.").arg(rawTexFormat);
        return res;
    }
    if (!isValidSyncType(rawSyncType)) {
        res.errorMessage = QStringLiteral("Invalid sprite synchronization type value: %1.").arg(rawSyncType);
        return res;
    }
    if (numFrames <= 0 || numFrames > kMaxFramesLimit) {
        res.errorMessage = QStringLiteral("Invalid or out-of-range frame count: %1 (expected 1..%2).").arg(numFrames).arg(kMaxFramesLimit);
        return res;
    }
    if (maxWidth < 0 || maxHeight < 0 || maxWidth > kMaxDimensionLimit || maxHeight > kMaxDimensionLimit) {
        res.errorMessage = QStringLiteral("Invalid sprite max dimensions in header: %1x%2.").arg(maxWidth).arg(maxHeight);
        return res;
    }
    if (!std::isfinite(boundingRadius) || !std::isfinite(beamLength)) {
        res.warnings.append(QStringLiteral("Header contains non-finite floating-point metadata; preserved as read."));
    }

    uint16_t paletteCount = 0;
    if (!reader.readU16LE(paletteCount)) {
        res.errorMessage = QStringLiteral("Missing palette size field.");
        return res;
    }
    if (paletteCount == 0 || paletteCount > SpriteData::kMaxPaletteSize) {
        res.errorMessage = QStringLiteral("Invalid palette size: %1 (must be between 1 and 256).").arg(paletteCount);
        return res;
    }
    if (rawTexFormat == static_cast<int32_t>(SpriteTexFormat::IndexAlpha) &&
        paletteCount != SpriteData::kMaxPaletteSize) {
        res.errorMessage = QStringLiteral("SPR_INDEXALPHA requires a complete 256-color palette because entry 255 stores its tint color.");
        return res;
    }
    if (!reader.hasRemaining(static_cast<qsizetype>(paletteCount) * 3)) {
        res.errorMessage = QStringLiteral("Truncated palette data: expected %1 bytes for %2 colors.")
                               .arg(paletteCount * 3)
                               .arg(paletteCount);
        return res;
    }

    SpriteData sprite;
    sprite.type = static_cast<SpriteType>(rawType);
    sprite.texFormat = static_cast<SpriteTexFormat>(rawTexFormat);
    sprite.syncType = static_cast<SpriteSyncType>(rawSyncType);
    sprite.boundingRadius = boundingRadius;
    sprite.maxWidth = maxWidth;
    sprite.maxHeight = maxHeight;
    sprite.beamLength = beamLength;
    sprite.paletteCount = paletteCount;

    for (uint16_t i = 0; i < paletteCount; ++i) {
        uint8_t r = 0, g = 0, b = 0;
        if (!reader.readU8(r) || !reader.readU8(g) || !reader.readU8(b)) {
            res.errorMessage = QStringLiteral("Failed to read palette entry %1.").arg(i);
            return res;
        }
        sprite.palette[i] = RgbColor{r, g, b};
    }

    sprite.frames.reserve(static_cast<size_t>(numFrames));

    for (int32_t i = 0; i < numFrames; ++i) {
        int32_t frameTypeRaw = 0;
        if (!reader.readI32LE(frameTypeRaw)) {
            res.errorMessage = QStringLiteral("Unexpected end of file before frame %1.").arg(i);
            return res;
        }

        if (frameTypeRaw == static_cast<int32_t>(SpriteFrameType::Single)) {
            SpriteFrameEntry entry;
            entry.type = SpriteFrameType::Single;
            SpriteSubFrame sub;
            if (!readSingleSubFrame(reader, i, 0, sub, res.errorMessage)) {
                return res;
            }
            entry.subFrames.push_back(std::move(sub));
            sprite.frames.push_back(std::move(entry));
        } else if (frameTypeRaw == static_cast<int32_t>(SpriteFrameType::Group)) {
            int32_t subCount = 0;
            if (!reader.readI32LE(subCount)) {
                res.errorMessage = QStringLiteral("Truncated frame group header at frame %1.").arg(i);
                return res;
            }
            if (subCount <= 0 || subCount > kMaxSubFramesLimit) {
                res.errorMessage = QStringLiteral("Invalid sub-frame count (%1) in grouped frame %2.").arg(subCount).arg(i);
                return res;
            }
            if (!reader.hasRemaining(static_cast<qsizetype>(subCount) * 4)) {
                res.errorMessage = QStringLiteral("Truncated interval table in grouped frame %1.").arg(i);
                return res;
            }

            std::vector<float> intervals(static_cast<size_t>(subCount));
            float previousInterval = 0.0f;
            for (int32_t s = 0; s < subCount; ++s) {
                if (!reader.readF32LE(intervals[static_cast<size_t>(s)])) {
                    res.errorMessage = QStringLiteral("Failed to read interval %1 in grouped frame %2.").arg(s).arg(i);
                    return res;
                }
                const float interval = intervals[static_cast<size_t>(s)];
                if (!std::isfinite(interval) || interval <= previousInterval) {
                    res.errorMessage = QStringLiteral("Invalid or non-increasing interval %1 in grouped frame %2.").arg(s).arg(i);
                    return res;
                }
                previousInterval = interval;
            }

            SpriteFrameEntry entry;
            entry.type = SpriteFrameType::Group;
            entry.subFrames.reserve(static_cast<size_t>(subCount));
            for (int32_t s = 0; s < subCount; ++s) {
                SpriteSubFrame sub;
                sub.interval = intervals[static_cast<size_t>(s)];
                if (!readSingleSubFrame(reader, i, s, sub, res.errorMessage)) {
                    return res;
                }
                entry.subFrames.push_back(std::move(sub));
            }
            sprite.frames.push_back(std::move(entry));
        } else {
            res.errorMessage = QStringLiteral("Unsupported or invalid frame type (%1) at frame %2.").arg(frameTypeRaw).arg(i);
            return res;
        }
    }

    if (reader.remaining() > 0) {
        const qsizetype trailingSize = reader.remaining();
        sprite.trailingData.resize(trailingSize);
        if (!reader.readBytes(sprite.trailingData.data(), trailingSize)) {
            res.errorMessage = QStringLiteral("Failed to preserve trailing data after frame payloads.");
            return res;
        }
        res.warnings.append(QStringLiteral("File contains %1 trailing byte(s); they will be preserved on save.").arg(trailingSize));
    }

    res.sprite = std::move(sprite);
    res.ok = true;
    return res;
}

SprReadResult SprReader::readFromFile(const QString& filePath) {
    SprReadResult res;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("Unable to open file '%1': %2").arg(filePath, file.errorString());
        return res;
    }

    constexpr qint64 kMaxFileSize = 256LL * 1024LL * 1024LL; // 256 MB safety limit
    if (file.size() > kMaxFileSize) {
        res.errorMessage = QStringLiteral("File '%1' exceeds maximum supported size (%2 bytes).").arg(filePath).arg(file.size());
        return res;
    }

    const QByteArray bytes = file.readAll();
    if (bytes.size() != file.size()) {
        res.errorMessage = QStringLiteral("Failed to read complete file '%1'.").arg(filePath);
        return res;
    }
    return readFromBytes(bytes);
}

} // namespace gss
