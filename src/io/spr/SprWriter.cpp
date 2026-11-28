#include "SprWriter.h"
#include "BinaryStream.h"
#include "../filesystem/AtomicFileWriter.h"

namespace gss {

namespace {

bool writeSubFrame(BinaryWriter& writer, const SpriteSubFrame& sub, int frameIndex, QString& errorOut) {
    if (!sub.isValid()) {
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

    if (sprite.paletteCount == 0 || sprite.paletteCount > SpriteData::kMaxPaletteSize) {
        res.errorMessage = QStringLiteral("Invalid palette color count (%1). Must be 1..256.").arg(sprite.paletteCount);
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
        if (entry.subFrames.empty()) {
            res.errorMessage = QStringLiteral("Frame %1 contains no sub-frame data.").arg(i);
            return res;
        }

        if (entry.type == SpriteFrameType::Single) {
            writer.writeI32LE(static_cast<int32_t>(SpriteFrameType::Single));
            if (!writeSubFrame(writer, entry.subFrames.front(), static_cast<int>(i), res.errorMessage)) {
                return res;
            }
        } else {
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
        }
    }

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
