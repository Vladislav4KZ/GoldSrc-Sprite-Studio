#include "TgaCodec.h"
#include "../filesystem/AtomicFileWriter.h"

#include <QFile>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace gss {

namespace {

inline uint16_t readU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline void writeU16LE(QByteArray& out, uint16_t v) {
    out.append(static_cast<char>(v & 0xFF));
    out.append(static_cast<char>((v >> 8) & 0xFF));
}

void unpack16Bit(uint16_t val, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a, bool hasAlpha) {
    b = static_cast<uint8_t>(((val & 0x001F) * 255) / 31);
    g = static_cast<uint8_t>((((val >> 5) & 0x001F) * 255) / 31);
    r = static_cast<uint8_t>((((val >> 10) & 0x001F) * 255) / 31);
    a = hasAlpha ? ((val & 0x8000) ? 255 : 0) : 255;
}

} // namespace

TgaDecodeResult TgaCodec::decodeFromBytes(const QByteArray& bytes) {
    TgaDecodeResult res;
    if (bytes.size() < 18) {
        res.errorMessage = QStringLiteral("Invalid TGA file: shorter than 18-byte header.");
        return res;
    }

    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(bytes.constData());
    const uint8_t idLength = ptr[0];
    const uint8_t colorMapType = ptr[1];
    const uint8_t imageType = ptr[2];
    const uint16_t cmFirst = readU16LE(ptr + 3);
    const uint16_t cmLength = readU16LE(ptr + 5);
    const uint8_t cmEntryBits = ptr[7];
    const uint16_t width = readU16LE(ptr + 12);
    const uint16_t height = readU16LE(ptr + 14);
    const uint8_t pixelDepth = ptr[16];
    const uint8_t descriptor = ptr[17];

    if (width == 0 || height == 0 || width > 8192 || height > 8192) {
        res.errorMessage = QStringLiteral("Invalid TGA dimensions: %1x%2.").arg(width).arg(height);
        return res;
    }

    const bool isRle = (imageType == 9 || imageType == 10 || imageType == 11);
    const uint8_t baseType = isRle ? static_cast<uint8_t>(imageType - 8) : imageType;
    if (baseType != 1 && baseType != 2 && baseType != 3) {
        res.errorMessage = QStringLiteral("Unsupported TGA image type: %1.").arg(imageType);
        return res;
    }

    if (pixelDepth != 8 && pixelDepth != 15 && pixelDepth != 16 && pixelDepth != 24 && pixelDepth != 32) {
        res.errorMessage = QStringLiteral("Unsupported TGA bit depth: %1 bpp.").arg(pixelDepth);
        return res;
    }

    qsizetype offset = 18 + static_cast<qsizetype>(idLength);
    if (offset > bytes.size()) {
        res.errorMessage = QStringLiteral("Truncated TGA image ID field.");
        return res;
    }

    // Read optional color map
    std::vector<uint32_t> colorMap;
    if (colorMapType == 1 && cmLength > 0) {
        const int entryBytes = (cmEntryBits + 7) / 8;
        if (entryBytes < 2 || entryBytes > 4) {
            res.errorMessage = QStringLiteral("Unsupported TGA color map entry size: %1 bits.").arg(cmEntryBits);
            return res;
        }
        const qsizetype cmTotalBytes = static_cast<qsizetype>(cmLength) * entryBytes;
        if (offset + cmTotalBytes > bytes.size()) {
            res.errorMessage = QStringLiteral("Truncated TGA color map.");
            return res;
        }
        colorMap.resize(static_cast<size_t>(cmFirst) + static_cast<size_t>(cmLength), 0xFF000000U);
        for (uint16_t i = 0; i < cmLength; ++i) {
            const uint8_t* ce = ptr + offset + static_cast<qsizetype>(i) * entryBytes;
            uint8_t r = 0, g = 0, b = 0, a = 255;
            if (entryBytes == 2) {
                unpack16Bit(readU16LE(ce), r, g, b, a, cmEntryBits == 16);
            } else if (entryBytes == 3) {
                b = ce[0]; g = ce[1]; r = ce[2]; a = 255;
            } else {
                b = ce[0]; g = ce[1]; r = ce[2]; a = ce[3];
            }
            colorMap[static_cast<size_t>(cmFirst) + i] =
                (static_cast<uint32_t>(a) << 24) |
                (static_cast<uint32_t>(b) << 16) |
                (static_cast<uint32_t>(g) << 8) |
                static_cast<uint32_t>(r);
        }
        offset += cmTotalBytes;
    } else if (baseType == 1) {
        res.errorMessage = QStringLiteral("Indexed TGA image is missing its color map.");
        return res;
    }

    const int bytesPerPixel = (pixelDepth + 7) / 8;
    const size_t totalPixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    std::vector<uint8_t> rawPixels(totalPixels * static_cast<size_t>(bytesPerPixel));

    if (!isRle) {
        const qsizetype needed = static_cast<qsizetype>(rawPixels.size());
        if (offset + needed > bytes.size()) {
            res.errorMessage = QStringLiteral("Truncated TGA pixel data.");
            return res;
        }
        std::copy_n(ptr + offset, rawPixels.size(), rawPixels.begin());
    } else {
        size_t pxOut = 0;
        while (pxOut < totalPixels) {
            if (offset >= bytes.size()) {
                res.errorMessage = QStringLiteral("Truncated RLE TGA pixel stream.");
                return res;
            }
            const uint8_t packet = ptr[offset++];
            const size_t count = static_cast<size_t>(packet & 0x7F) + 1;
            if (pxOut + count > totalPixels) {
                res.errorMessage = QStringLiteral("Corrupted RLE packet exceeds TGA image pixel count.");
                return res;
            }
            if (packet & 0x80) {
                if (offset + bytesPerPixel > bytes.size()) {
                    res.errorMessage = QStringLiteral("Truncated RLE run packet in TGA.");
                    return res;
                }
                for (size_t i = 0; i < count; ++i) {
                    std::copy_n(ptr + offset, bytesPerPixel, &rawPixels[(pxOut + i) * static_cast<size_t>(bytesPerPixel)]);
                }
                offset += bytesPerPixel;
            } else {
                const qsizetype literalBytes = static_cast<qsizetype>(count) * bytesPerPixel;
                if (offset + literalBytes > bytes.size()) {
                    res.errorMessage = QStringLiteral("Truncated RLE raw packet in TGA.");
                    return res;
                }
                std::copy_n(ptr + offset, static_cast<size_t>(literalBytes), &rawPixels[pxOut * static_cast<size_t>(bytesPerPixel)]);
                offset += literalBytes;
            }
            pxOut += count;
        }
    }

    const bool topOrigin = (descriptor & 0x20) != 0;
    const bool rightOrigin = (descriptor & 0x10) != 0;
    const bool hasAlphaAttr = (descriptor & 0x0F) > 0;

    QImage img(width, height, QImage::Format_RGBA8888);

    for (int y = 0; y < height; ++y) {
        const int srcY = topOrigin ? y : (height - 1 - y);
        uint8_t* dst = img.scanLine(y);
        for (int x = 0; x < width; ++x) {
            const int srcX = rightOrigin ? (width - 1 - x) : x;
            const size_t srcIdx = (static_cast<size_t>(srcY) * width + static_cast<size_t>(srcX)) * static_cast<size_t>(bytesPerPixel);
            const uint8_t* sp = &rawPixels[srcIdx];

            uint8_t r = 0, g = 0, b = 0, a = 255;
            if (baseType == 1) {
                const uint32_t colorIdx = (bytesPerPixel == 1) ? sp[0] : readU16LE(sp);
                if (colorIdx < colorMap.size()) {
                    const uint32_t c = colorMap[colorIdx];
                    r = static_cast<uint8_t>(c & 0xFF);
                    g = static_cast<uint8_t>((c >> 8) & 0xFF);
                    b = static_cast<uint8_t>((c >> 16) & 0xFF);
                    a = static_cast<uint8_t>((c >> 24) & 0xFF);
                }
            } else if (baseType == 3) {
                r = g = b = sp[0];
                a = (bytesPerPixel == 2 && hasAlphaAttr) ? sp[1] : 255;
            } else {
                if (bytesPerPixel == 2) {
                    unpack16Bit(readU16LE(sp), r, g, b, a, pixelDepth == 16 && hasAlphaAttr);
                } else if (bytesPerPixel == 3) {
                    b = sp[0]; g = sp[1]; r = sp[2]; a = 255;
                } else {
                    b = sp[0]; g = sp[1]; r = sp[2]; a = hasAlphaAttr ? sp[3] : 255;
                }
            }

            dst[x * 4 + 0] = r;
            dst[x * 4 + 1] = g;
            dst[x * 4 + 2] = b;
            dst[x * 4 + 3] = a;
        }
    }

    res.image = std::move(img);
    res.ok = true;
    return res;
}

TgaDecodeResult TgaCodec::loadFromFile(const QString& filePath) {
    TgaDecodeResult res;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("Unable to open TGA file '%1': %2").arg(filePath, file.errorString());
        return res;
    }
    return decodeFromBytes(file.readAll());
}

QByteArray TgaCodec::encodeToBytes(const QImage& sourceImage, bool rleCompress) {
    if (sourceImage.isNull() || sourceImage.width() <= 0 || sourceImage.height() <= 0 ||
        sourceImage.width() > 65535 || sourceImage.height() > 65535) {
        return {};
    }

    QImage img = sourceImage.convertToFormat(QImage::Format_RGBA8888);
    const int w = img.width();
    const int h = img.height();
    const bool hasAlpha = sourceImage.hasAlphaChannel();
    const int bpp = hasAlpha ? 4 : 3;

    QByteArray out;
    out.reserve(18 + w * h * bpp);

    out.append(static_cast<char>(0)); // idLength
    out.append(static_cast<char>(0)); // colorMapType
    out.append(static_cast<char>(rleCompress ? 10 : 2)); // true-color (RLE or raw)
    writeU16LE(out, 0); // cmFirst
    writeU16LE(out, 0); // cmLength
    out.append(static_cast<char>(0)); // cmEntryBits
    writeU16LE(out, 0); // xOrigin
    writeU16LE(out, 0); // yOrigin
    writeU16LE(out, static_cast<uint16_t>(w));
    writeU16LE(out, static_cast<uint16_t>(h));
    out.append(static_cast<char>(bpp * 8));
    // Bit 5 set => top-to-bottom; lower nibble = alpha bits (8 for 32-bit, 0 for 24-bit)
    out.append(static_cast<char>(0x20 | (hasAlpha ? 8 : 0)));

    auto writePixel = [&](const uint8_t* rgba) {
        out.append(static_cast<char>(rgba[2])); // B
        out.append(static_cast<char>(rgba[1])); // G
        out.append(static_cast<char>(rgba[0])); // R
        if (hasAlpha) {
            out.append(static_cast<char>(rgba[3])); // A
        }
    };

    auto samePixel = [&](const uint8_t* a, const uint8_t* b) {
        if (a[0] != b[0] || a[1] != b[1] || a[2] != b[2]) return false;
        return !hasAlpha || a[3] == b[3];
    };

    if (!rleCompress) {
        for (int y = 0; y < h; ++y) {
            const uint8_t* line = img.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                writePixel(line + x * 4);
            }
        }
    } else {
        // Scanline-aware RLE encoding
        for (int y = 0; y < h; ++y) {
            const uint8_t* line = img.constScanLine(y);
            int x = 0;
            while (x < w) {
                const int maxRun = std::min(128, w - x);
                int runLen = 1;
                while (runLen < maxRun && samePixel(line + x * 4, line + (x + runLen) * 4)) {
                    ++runLen;
                }
                if (runLen >= 2) {
                    out.append(static_cast<char>(0x80 | (runLen - 1)));
                    writePixel(line + x * 4);
                    x += runLen;
                } else {
                    int rawLen = 1;
                    while (rawLen < maxRun) {
                        if (rawLen + 1 < maxRun &&
                            samePixel(line + (x + rawLen) * 4, line + (x + rawLen + 1) * 4)) {
                            break;
                        }
                        ++rawLen;
                    }
                    out.append(static_cast<char>(rawLen - 1));
                    for (int k = 0; k < rawLen; ++k) {
                        writePixel(line + (x + k) * 4);
                    }
                    x += rawLen;
                }
            }
        }
    }

    return out;
}

bool TgaCodec::saveToFile(const QString& filePath,
                          const QImage& image,
                          bool rleCompress,
                          QString* errorMessage) {
    const QByteArray bytes = encodeToBytes(image, rleCompress);
    if (bytes.isEmpty()) {
        if (errorMessage) *errorMessage = QStringLiteral("Cannot encode empty or oversized image to TGA.");
        return false;
    }
    return AtomicFileWriter::writeAll(filePath, bytes, errorMessage);
}

} // namespace gss
