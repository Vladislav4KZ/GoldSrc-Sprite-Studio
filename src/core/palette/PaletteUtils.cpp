#include "PaletteUtils.h"

#include "../../io/filesystem/AtomicFileWriter.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <limits>

namespace gss {

std::array<RgbColor, 256> PaletteUtils::createDefaultPalette() {
    std::array<RgbColor, 256> pal{};
    // 0..15: 16 grayscale ramp
    for (int i = 0; i < 16; ++i) {
        const uint8_t v = static_cast<uint8_t>((i * 255) / 15);
        pal[i] = RgbColor{v, v, v};
    }
    // 16..231: 6x6x6 color cube (216 colors)
    int idx = 16;
    for (int r = 0; r < 6; ++r) {
        for (int g = 0; g < 6; ++g) {
            for (int b = 0; b < 6; ++b) {
                pal[idx++] = RgbColor{
                    static_cast<uint8_t>(r * 51),
                    static_cast<uint8_t>(g * 51),
                    static_cast<uint8_t>(b * 51)
                };
            }
        }
    }
    // 232..254: warm/cool utility ramp
    for (int i = 232; i < 255; ++i) {
        const int t = i - 232;
        pal[i] = RgbColor{
            static_cast<uint8_t>(std::clamp(t * 11, 0, 255)),
            static_cast<uint8_t>(std::clamp(t * 7 + 40, 0, 255)),
            static_cast<uint8_t>(std::clamp(255 - t * 10, 0, 255))
        };
    }
    // 255: classic GoldSrc alpha-test blue
    pal[255] = RgbColor{0, 0, 255};
    return pal;
}

uint8_t PaletteUtils::findNearestColor(const RgbColor& color,
                                         const std::array<RgbColor, 256>& palette,
                                         int maxSearchColors,
                                         int skipIndex) {
    const int limit = std::clamp(maxSearchColors, 1, 256);
    int bestIndex = 0;
    int64_t bestDist = std::numeric_limits<int64_t>::max();

    for (int i = 0; i < limit; ++i) {
        if (i == skipIndex) {
            continue;
        }
        const int64_t dr = static_cast<int64_t>(color.r) - static_cast<int64_t>(palette[i].r);
        const int64_t dg = static_cast<int64_t>(color.g) - static_cast<int64_t>(palette[i].g);
        const int64_t db = static_cast<int64_t>(color.b) - static_cast<int64_t>(palette[i].b);
        // Weighted perceptual RGB distance (Redmean approximation)
        const int64_t rmean = (static_cast<int64_t>(color.r) + static_cast<int64_t>(palette[i].r)) / 2;
        const int64_t dist = (((512 + rmean) * dr * dr) >> 8) + 4 * dg * dg + (((767 - rmean) * db * db) >> 8);
        if (dist < bestDist) {
            bestDist = dist;
            bestIndex = i;
            if (dist == 0) {
                break;
            }
        }
    }
    return static_cast<uint8_t>(bestIndex);
}

PaletteLoadResult PaletteUtils::loadPaletteFile(const QString& filePath) {
    PaletteLoadResult res;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("Cannot open palette file: %1").arg(file.errorString());
        return res;
    }

    const QByteArray raw = file.readAll();
    const QString ext = QFileInfo(filePath).suffix().toLower();

    // 1. JASC-PAL text format
    if (raw.startsWith("JASC-PAL")) {
        const QString text = QString::fromUtf8(raw);
        const QStringList lines = text.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);
        if (lines.size() < 4) {
            res.errorMessage = QStringLiteral("Invalid JASC-PAL header.");
            return res;
        }
        bool okCount = false;
        const int count = lines[2].trimmed().toInt(&okCount);
        if (!okCount || count <= 0 || count > 256) {
            res.errorMessage = QStringLiteral("Invalid color count in JASC-PAL file.");
            return res;
        }
        int parsed = 0;
        for (int i = 3; i < lines.size() && parsed < count; ++i) {
            const QStringList parts = lines[i].trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 3) {
                res.palette[parsed].r = static_cast<uint8_t>(std::clamp(parts[0].toInt(), 0, 255));
                res.palette[parsed].g = static_cast<uint8_t>(std::clamp(parts[1].toInt(), 0, 255));
                res.palette[parsed].b = static_cast<uint8_t>(std::clamp(parts[2].toInt(), 0, 255));
                ++parsed;
            }
        }
        if (parsed == 0) {
            res.errorMessage = QStringLiteral("No palette entries found in JASC-PAL file.");
            return res;
        }
        res.colorCount = static_cast<uint16_t>(parsed);
        res.ok = true;
        return res;
    }

    // 2. GIMP Palette (.gpl)
    if (raw.startsWith("GIMP Palette") || ext == QStringLiteral("gpl")) {
        const QString text = QString::fromUtf8(raw);
        const QStringList lines = text.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);
        int parsed = 0;
        for (const QString& line : lines) {
            const QString trimmed = line.trimmed();
            if (trimmed.isEmpty() || trimmed.startsWith('#') ||
                trimmed.startsWith(QStringLiteral("GIMP")) ||
                trimmed.startsWith(QStringLiteral("Name:")) ||
                trimmed.startsWith(QStringLiteral("Columns:"))) {
                continue;
            }
            const QStringList parts = trimmed.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 3) {
                bool okR = false, okG = false, okB = false;
                const int r = parts[0].toInt(&okR);
                const int g = parts[1].toInt(&okG);
                const int b = parts[2].toInt(&okB);
                if (okR && okG && okB && parsed < 256) {
                    res.palette[parsed++] = RgbColor{
                        static_cast<uint8_t>(std::clamp(r, 0, 255)),
                        static_cast<uint8_t>(std::clamp(g, 0, 255)),
                        static_cast<uint8_t>(std::clamp(b, 0, 255))
                    };
                }
            }
        }
        if (parsed == 0) {
            res.errorMessage = QStringLiteral("No valid color entries in GIMP palette file.");
            return res;
        }
        res.colorCount = static_cast<uint16_t>(parsed);
        res.ok = true;
        return res;
    }

    // 3. Microsoft RIFF PAL
    if (raw.size() >= 24 && raw.startsWith("RIFF") && raw.mid(8, 4) == "PAL ") {
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(raw.constData());
        const uint16_t count = static_cast<uint16_t>(ptr[22]) | (static_cast<uint16_t>(ptr[23]) << 8);
        const int entries = std::min<int>(count, 256);
        if (raw.size() < 24 + entries * 4) {
            res.errorMessage = QStringLiteral("Truncated RIFF PAL file.");
            return res;
        }
        for (int i = 0; i < entries; ++i) {
            const int off = 24 + i * 4;
            res.palette[i] = RgbColor{ptr[off], ptr[off + 1], ptr[off + 2]};
        }
        res.colorCount = static_cast<uint16_t>(entries);
        res.ok = true;
        return res;
    }

    // 4. Raw 768-byte RGB or Adobe .act (768 or 772 bytes)
    if (raw.size() == 768 || raw.size() == 772) {
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(raw.constData());
        int count = 256;
        if (raw.size() == 772) {
            const uint16_t actCount = (static_cast<uint16_t>(ptr[768]) << 8) | static_cast<uint16_t>(ptr[769]);
            if (actCount >= 1 && actCount <= 256) {
                count = actCount;
            }
        }
        for (int i = 0; i < count; ++i) {
            res.palette[i] = RgbColor{ptr[i * 3], ptr[i * 3 + 1], ptr[i * 3 + 2]};
        }
        res.colorCount = static_cast<uint16_t>(count);
        res.ok = true;
        return res;
    }

    res.errorMessage = QStringLiteral("Unrecognized or unsupported palette file format.");
    return res;
}

bool PaletteUtils::savePaletteFile(const QString& filePath,
                                   const std::array<RgbColor, 256>& palette,
                                   QString* errorMessage) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    QByteArray out;

    if (ext == QStringLiteral("gpl")) {
        QTextStream ts(&out);
        ts << "GIMP Palette\n";
        ts << "Name: GoldSrc Sprite Palette\n";
        ts << "Columns: 16\n#\n";
        for (int i = 0; i < 256; ++i) {
            ts << qSetFieldWidth(3) << palette[i].r << qSetFieldWidth(0) << " "
               << qSetFieldWidth(3) << palette[i].g << qSetFieldWidth(0) << " "
               << qSetFieldWidth(3) << palette[i].b << qSetFieldWidth(0)
               << "\tColor " << i << "\n";
        }
        ts.flush();
    } else if (ext == QStringLiteral("act")) {
        out.resize(772);
        for (int i = 0; i < 256; ++i) {
            out[i * 3 + 0] = static_cast<char>(palette[i].r);
            out[i * 3 + 1] = static_cast<char>(palette[i].g);
            out[i * 3 + 2] = static_cast<char>(palette[i].b);
        }
        out[768] = static_cast<char>(1);   // 256 high byte
        out[769] = static_cast<char>(0);   // 256 low byte
        out[770] = static_cast<char>(0);
        out[771] = static_cast<char>(255); // transparent index 255
    } else if (ext == QStringLiteral("bin") || ext == QStringLiteral("lmp")) {
        out.resize(768);
        for (int i = 0; i < 256; ++i) {
            out[i * 3 + 0] = static_cast<char>(palette[i].r);
            out[i * 3 + 1] = static_cast<char>(palette[i].g);
            out[i * 3 + 2] = static_cast<char>(palette[i].b);
        }
    } else {
        // Default: JASC-PAL (.pal)
        QTextStream ts(&out);
        ts << "JASC-PAL\n0100\n256\n";
        for (int i = 0; i < 256; ++i) {
            ts << palette[i].r << " " << palette[i].g << " " << palette[i].b << "\n";
        }
        ts.flush();
    }

    return AtomicFileWriter::writeAll(filePath, out, errorMessage);
}

} // namespace gss
