#include "ImageIO.h"
#include "TgaCodec.h"
#include "../filesystem/AtomicFileWriter.h"
#include "../../core/sprite/SpriteRenderer.h"

#include <QBuffer>
#include <QCollator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <algorithm>

namespace gss {

ImageFormat ImageIO::detectFormatFromExtension(const QString& filePath) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == QStringLiteral("png")) return ImageFormat::Png;
    if (ext == QStringLiteral("bmp")) return ImageFormat::Bmp;
    if (ext == QStringLiteral("tga")) return ImageFormat::Tga;
    return ImageFormat::Auto;
}

QString ImageIO::formatExtension(ImageFormat fmt) {
    switch (fmt) {
        case ImageFormat::Png: return QStringLiteral("png");
        case ImageFormat::Bmp: return QStringLiteral("bmp");
        case ImageFormat::Tga: return QStringLiteral("tga");
        default: return QStringLiteral("png");
    }
}

ImageLoadResult ImageIO::loadImage(const QString& filePath) {
    ImageLoadResult res;
    if (detectFormatFromExtension(filePath) == ImageFormat::Tga) {
        TgaDecodeResult tga = TgaCodec::loadFromFile(filePath);
        res.ok = tga.ok;
        res.image = std::move(tga.image);
        res.errorMessage = tga.errorMessage;
        return res;
    }

    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) {
        res.errorMessage = QStringLiteral("Failed to load image '%1': %2")
                               .arg(filePath, reader.errorString());
        return res;
    }

    res.image = img.convertToFormat(QImage::Format_RGBA8888);
    res.ok = true;
    return res;
}

bool ImageIO::saveImage(const QString& filePath,
                        const QImage& image,
                        ImageFormat format,
                        QString* errorMessage) {
    if (image.isNull()) {
        if (errorMessage) *errorMessage = QStringLiteral("Cannot save an empty image.");
        return false;
    }

    ImageFormat resolved = format;
    if (resolved == ImageFormat::Auto) {
        resolved = detectFormatFromExtension(filePath);
        if (resolved == ImageFormat::Auto) {
            resolved = ImageFormat::Png;
        }
    }

    if (resolved == ImageFormat::Tga) {
        return TgaCodec::saveToFile(filePath, image, true, errorMessage);
    }

    const char* qtFmt = (resolved == ImageFormat::Bmp) ? "BMP" : "PNG";
    QByteArray bufferBytes;
    QBuffer buf(&bufferBytes);
    buf.open(QIODevice::WriteOnly);

    QImage toWrite = image;
    if (resolved == ImageFormat::Bmp && image.hasAlphaChannel()) {
        // Standard 24-bit RGB BMP compatibility when alpha is not supported cleanly across viewers
        toWrite = image.convertToFormat(QImage::Format_ARGB32);
    }

    QImageWriter writer(&buf, qtFmt);
    if (!writer.write(toWrite)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to encode %1 image: %2")
                                .arg(QString::fromLatin1(qtFmt), writer.errorString());
        }
        return false;
    }

    return AtomicFileWriter::writeAll(filePath, bufferBytes, errorMessage);
}

std::vector<QImage> ImageIO::sliceSpriteSheet(const QImage& sheet,
                                              const SpriteSheetSliceOptions& options) {
    std::vector<QImage> cells;
    if (sheet.isNull() || options.rows <= 0 || options.columns <= 0) {
        return cells;
    }

    const int usableW = std::max(1, sheet.width() - options.offsetX);
    const int usableH = std::max(1, sheet.height() - options.offsetY);

    const int cellW = options.cellWidth > 0
        ? options.cellWidth
        : std::max(1, (usableW - options.spacingX * (options.columns - 1)) / options.columns);
    const int cellH = options.cellHeight > 0
        ? options.cellHeight
        : std::max(1, (usableH - options.spacingY * (options.rows - 1)) / options.rows);

    QImage rgba = sheet.convertToFormat(QImage::Format_RGBA8888);

    for (int r = 0; r < options.rows; ++r) {
        for (int c = 0; c < options.columns; ++c) {
            const int x = options.offsetX + c * (cellW + options.spacingX);
            const int y = options.offsetY + r * (cellH + options.spacingY);
            if (x >= rgba.width() || y >= rgba.height()) {
                continue;
            }
            const int copyW = std::min(cellW, rgba.width() - x);
            const int copyH = std::min(cellH, rgba.height() - y);
            if (copyW <= 0 || copyH <= 0) {
                continue;
            }

            QImage cell = rgba.copy(x, y, copyW, copyH);
            if (options.skipEmptyCells) {
                bool anyOpaque = false;
                for (int py = 0; py < cell.height() && !anyOpaque; ++py) {
                    const uint8_t* line = cell.constScanLine(py);
                    for (int px = 0; px < cell.width(); ++px) {
                        if (line[px * 4 + 3] > 0) {
                            anyOpaque = true;
                            break;
                        }
                    }
                }
                if (!anyOpaque) continue;
            }
            cells.push_back(std::move(cell));
        }
    }
    return cells;
}

QImage ImageIO::buildSpriteSheet(const std::vector<int>& flatFrameIndices,
                                 const SpriteData& sprite,
                                 int columns,
                                 int padding,
                                 const QColor& background) {
    if (flatFrameIndices.empty()) {
        return QImage();
    }

    const int cols = std::max(1, columns);
    const int rows = (static_cast<int>(flatFrameIndices.size()) + cols - 1) / cols;
    const int pad = std::max(0, padding);

    int cellW = 1;
    int cellH = 1;
    for (int idx : flatFrameIndices) {
        if (const SpriteSubFrame* sub = sprite.displayFrameAt(idx)) {
            cellW = std::max(cellW, sub->width);
            cellH = std::max(cellH, sub->height);
        }
    }

    const int totalW = cols * cellW + std::max(0, cols - 1) * pad;
    const int totalH = rows * cellH + std::max(0, rows - 1) * pad;

    QImage sheet(totalW, totalH, QImage::Format_RGBA8888);
    sheet.fill(background);

    QPainter painter(&sheet);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);

    for (size_t i = 0; i < flatFrameIndices.size(); ++i) {
        const SpriteSubFrame* sub = sprite.displayFrameAt(flatFrameIndices[i]);
        if (!sub) continue;

        const int r = static_cast<int>(i) / cols;
        const int c = static_cast<int>(i) % cols;
        const int x = c * (cellW + pad) + (cellW - sub->width) / 2;
        const int y = r * (cellH + pad) + (cellH - sub->height) / 2;

        QImage frameImg = SpriteRenderer::renderFrameToRgba(*sub, sprite, true);
        painter.drawImage(x, y, frameImg);
    }

    return sheet;
}

bool ImageIO::writeMetadataSidecar(const QString& jsonPath,
                                   const SpriteData& sprite,
                                   const std::vector<int>& exportedFrameIndices,
                                   QString* errorMessage) {
    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("goldsrc-spr-v2-metadata"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("sprite_type"), spriteTypeIdentifier(sprite.type));
    root.insert(QStringLiteral("sprite_type_id"), static_cast<int>(sprite.type));
    root.insert(QStringLiteral("tex_format"), texFormatIdentifier(sprite.texFormat));
    root.insert(QStringLiteral("tex_format_id"), static_cast<int>(sprite.texFormat));
    root.insert(QStringLiteral("sync_type"), syncTypeIdentifier(sprite.syncType));
    root.insert(QStringLiteral("sync_type_id"), static_cast<int>(sprite.syncType));
    root.insert(QStringLiteral("bounding_radius"), static_cast<double>(sprite.boundingRadius));
    root.insert(QStringLiteral("beam_length"), static_cast<double>(sprite.beamLength));
    root.insert(QStringLiteral("max_width"), sprite.maxWidth);
    root.insert(QStringLiteral("max_height"), sprite.maxHeight);

    QJsonArray framesArray;
    for (int flatIdx : exportedFrameIndices) {
        int ei = 0, si = 0;
        if (!sprite.locateFlatFrame(flatIdx, ei, si)) continue;
        const auto& entry = sprite.frames[ei];
        const auto& sub = entry.subFrames[si];

        QJsonObject fObj;
        fObj.insert(QStringLiteral("flat_index"), flatIdx);
        fObj.insert(QStringLiteral("entry_index"), ei);
        fObj.insert(QStringLiteral("sub_index"), si);
        fObj.insert(QStringLiteral("is_group"), entry.isGroup());
        fObj.insert(QStringLiteral("origin_x"), sub.originX);
        fObj.insert(QStringLiteral("origin_y"), sub.originY);
        fObj.insert(QStringLiteral("width"), sub.width);
        fObj.insert(QStringLiteral("height"), sub.height);
        fObj.insert(QStringLiteral("interval"), static_cast<double>(sub.interval));
        framesArray.append(fObj);
    }
    root.insert(QStringLiteral("frames"), framesArray);

    const QJsonDocument doc(root);
    return AtomicFileWriter::writeAll(jsonPath, doc.toJson(QJsonDocument::Indented), errorMessage);
}

SpriteMetadataSidecar ImageIO::readMetadataSidecar(const QString& jsonPath) {
    SpriteMetadataSidecar res;
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("Failed to open metadata file: %1").arg(file.errorString());
        return res;
    }

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        res.errorMessage = QStringLiteral("Invalid metadata JSON: %1").arg(err.errorString());
        return res;
    }

    const QJsonObject root = doc.object();
    const int st = root.value(QStringLiteral("sprite_type_id")).toInt(2);
    const int tf = root.value(QStringLiteral("tex_format_id")).toInt(3);
    const int sy = root.value(QStringLiteral("sync_type_id")).toInt(0);
    if (isValidSpriteType(st)) res.type = static_cast<SpriteType>(st);
    if (isValidTexFormat(tf)) res.texFormat = static_cast<SpriteTexFormat>(tf);
    if (isValidSyncType(sy)) res.syncType = static_cast<SpriteSyncType>(sy);
    res.boundingRadius = static_cast<float>(root.value(QStringLiteral("bounding_radius")).toDouble(0.0));
    res.beamLength = static_cast<float>(root.value(QStringLiteral("beam_length")).toDouble(0.0));

    const QJsonArray arr = root.value(QStringLiteral("frames")).toArray();
    for (const QJsonValue& val : arr) {
        const QJsonObject obj = val.toObject();
        SpriteMetadataSidecar::FrameMeta fm;
        fm.originX = obj.value(QStringLiteral("origin_x")).toInt(0);
        fm.originY = obj.value(QStringLiteral("origin_y")).toInt(0);
        fm.width = obj.value(QStringLiteral("width")).toInt(0);
        fm.height = obj.value(QStringLiteral("height")).toInt(0);
        fm.interval = static_cast<float>(obj.value(QStringLiteral("interval")).toDouble(0.1));
        fm.groupIndex = obj.value(QStringLiteral("is_group")).toBool(false)
            ? obj.value(QStringLiteral("entry_index")).toInt(-1)
            : -1;
        res.frames.push_back(fm);
    }

    res.ok = true;
    return res;
}

QStringList ImageIO::naturalSortPaths(const QStringList& paths) {
    QStringList sorted = paths;
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(sorted.begin(), sorted.end(), [&collator](const QString& a, const QString& b) {
        return collator.compare(QFileInfo(a).fileName(), QFileInfo(b).fileName()) < 0;
    });
    return sorted;
}

} // namespace gss
