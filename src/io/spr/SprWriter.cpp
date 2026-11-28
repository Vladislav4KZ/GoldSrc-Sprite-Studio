#include "SprWriter.h"
#include "BinaryStream.h"
#include "../filesystem/AtomicFileWriter.h"

#include <cmath>

namespace gss {

namespace {

constexpr int32_t kMaxFramesLimit = 10000;
constexpr int32_t kMaxDimensionLimit = 8192;
constexpr int32_t kMaxSubFramesLimit = 4096;

bool writeSubFrame(BinaryWriter& writer, const SpriteSubFrame& sub, int frameIndex, QString& errorOut) {
    if (sub.width > kMaxDimensionLimit || sub.height > kMaxDimensionLimit || !sub.isValid()) {
        errorOut = QStringLiteral("Frame %1 has invalid dimensions or mismatched pixel buffer.").arg(frameIndex);
        return false;
    }
    writer.writeI32LE(sub.originX);
    writer.writeI32LE(sub.originY);
    writer.writeI32LE(sub.width);
    writer.writeI32LE(sub.height);
    writer.writeBytes(sub.pixels.data(), static_cast<qsizetype>(sub.pixels.size()));
    return true;
}

} // namespace

SprWriteResult SprWriter::serializeToBytes(const SpriteData& sprite) {
    SprWriteResult res;

    if (!isValidSpriteType(static_cast<int32_t>(sprite.type)) ||
        !isValidTexFormat(static_cast<int32_t>(sprite.texFormat)) ||
        !isValidSyncType(static_cast<int32_t>(sprite.syncType))) {
        res.errorMessage = QStringLiteral("Sprite contains an invalid header enum value.");
        return res;
    }
    if (sprite.paletteCount == 0 || sprite.paletteCount > SpriteData::kMaxPaletteSize) {
        res.errorMessage = QStringLiteral("Invalid palette color count (%1). Must be 1..256.").arg(sprite.paletteCount);
        return res;
    }
    if (sprite.texFormat == SpriteTexFormat::IndexAlpha &&
        sprite.paletteCount != SpriteData::kMaxPaletteSize) {
        res.errorMessage = QStringLiteral("SPR_INDEXALPHA requires a complete 256-color palette because entry 255 stores its tint color.");
        return res;
    }
    if (sprite.frames.empty() || sprite.frames.size() > static_cast<size_t>(kMaxFramesLimit)) {
        res.errorMessage = QStringLiteral("Invalid frame count (%1). Must be 1..%2.").arg(static_cast<qulonglong>(sprite.frames.size())).arg(kMaxFramesLimit);
        return res;
    }
    if (sprite.maxWidth < 0 || sprite.maxHeight < 0 ||
        sprite.maxWidth > kMaxDimensionLimit || sprite.maxHeight > kMaxDimensionLimit) {
        res.errorMessage = QStringLiteral("Invalid sprite maximum dimensions: %1x%2.").arg(sprite.maxWidth).arg(sprite.maxHeight);
        return res;
    }

    BinaryWriter writer;
    writer.writeBytes("IDSP", 4);
    writer.writeI32LE(SpriteData::kSprVersion);
    writer.writeI32LE(static_cast<int32_t>(sprite.type));
    writer.writeI32LE(static_cast<int32_t>(sprite.texFormat));
    writer.writeF32LE(sprite.boundingRadius);
    writer.writeI32LE(sprite.maxWidth);
    writer.writeI32LE(sprite.maxHeight);
    writer.writeI32LE(static_cast<int32_t>(sprite.frames.size()));
    writer.writeF32LE(sprite.beamLength);
    writer.writeI32LE(static_cast<int32_t>(sprite.syncType));

    writer.writeU16LE(sprite.paletteCount);
    for (uint16_t i = 0; i < sprite.paletteCount; ++i) {
        writer.writeU8(sprite.palette[i].r);
        writer.writeU8(sprite.palette[i].g);
        writer.writeU8(sprite.palette[i].b);
    }

    for (size_t i = 0; i < sprite.frames.size(); ++i) {
        const auto& entry = sprite.frames[i];
        if (entry.type == SpriteFrameType::Single) {
            if (entry.subFrames.size() != 1) {
                res.errorMessage = QStringLiteral("Single frame %1 must contain exactly one sub-frame.").arg(i);
                return res;
            }
            writer.writeI32LE(static_cast<int32_t>(SpriteFrameType::Single));
            if (!writeSubFrame(writer, entry.subFrames.front(), static_cast<int>(i), res.errorMessage)) {
                return res;
            }
        } else if (entry.type == SpriteFrameType::Group) {
            if (entry.subFrames.empty() || entry.subFrames.size() > static_cast<size_t>(kMaxSubFramesLimit)) {
                res.errorMessage = QStringLiteral("Grouped frame %1 has an invalid sub-frame count.").arg(i);
                return res;
            }
            float previousInterval = 0.0f;
            for (const auto& sub : entry.subFrames) {
                if (!std::isfinite(sub.interval) || sub.interval <= previousInterval) {
                    res.errorMessage = QStringLiteral("Grouped frame %1 has non-finite or non-increasing cumulative intervals.").arg(i);
                    return res;
                }
                previousInterval = sub.interval;
                if (sub.width <= 0 || sub.height <= 0 ||
                    sub.width > kMaxDimensionLimit || sub.height > kMaxDimensionLimit || !sub.isValid()) {
                    res.errorMessage = QStringLiteral("Grouped frame %1 contains invalid sub-frame dimensions or pixels.").arg(i);
                    return res;
                }
            }
            writer.writeI32LE(static_cast<int32_t>(SpriteFrameType::Group));
            writer.writeI32LE(static_cast<int32_t>(entry.subFrames.size()));
            for (const auto& sub : entry.subFrames) {
                writer.writeF32LE(sub.interval);
            }
            for (const auto& sub : entry.subFrames) {
                if (!writeSubFrame(writer, sub, static_cast<int>(i), res.errorMessage)) {
                    return res;
                }
            }
        } else {
            res.errorMessage = QStringLiteral("Frame %1 has an invalid frame type.").arg(i);
            return res;
        }
    }

    writer.writeBytes(sprite.trailingData.constData(), sprite.trailingData.size());
    res.bytes = writer.data();
    res.ok = true;
    return res;
}

bool SprWriter::writeToFile(const SpriteData& sprite,
                            const QString& filePath,
                            QString* errorMessage) {
    const SprWriteResult ser = serializeToBytes(sprite);
    if (!ser.ok) {
        if (errorMessage) *errorMessage = ser.errorMessage;
        return false;
    }
    return AtomicFileWriter::writeAll(filePath, ser.bytes, errorMessage);
}

} // namespace gss
