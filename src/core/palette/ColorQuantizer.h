#pragma once

#include "../sprite/SpriteData.h"

#include <QColor>
#include <QImage>
#include <array>
#include <vector>

namespace gss {

enum class DitherMode {
    None = 0,
    FloydSteinberg = 1
};

struct QuantizeOptions {
    SpriteTexFormat targetFormat = SpriteTexFormat::AlphaTest;
    DitherMode dither = DitherMode::None;
    bool useCustomPalette = false;
    std::array<RgbColor, 256> customPalette{};
    int alphaThreshold = 128;        // Pixels with alpha < threshold become transparent (index 255 in AlphaTest)
    bool useChromaKey = false;
    QColor chromaKeyColor = QColor(0, 0, 255);
    int chromaTolerance = 8;
    QColor indexAlphaTint = QColor(255, 255, 255);
    bool autoDetectIndexAlphaTint = true;
};

struct QuantizedFrameResult {
    SpriteSubFrame frame;
    std::array<RgbColor, 256> palette{};
};

class ColorQuantizer {
public:
    // Generates an optimal palette (<= maxColors) from one or more RGBA images using Median-Cut,
    // optionally guaranteeing that specific pinned colors are preserved in the resulting palette.
    static std::array<RgbColor, 256> generatePalette(const std::vector<QImage>& images,
                                                     int maxColors = 255,
                                                     int alphaThreshold = 128,
                                                     const std::vector<RgbColor>& pinnedColors = {});

    // Converts a single RGBA image into an indexed SpriteSubFrame using the provided options.
    static QuantizedFrameResult quantizeImage(const QImage& sourceImage,
                                              const QuantizeOptions& options,
                                              int originX = 0,
                                              int originY = 0,
                                              float interval = 0.1f);

    // Remaps an existing SpriteSubFrame from oldPalette to newPalette.
    static std::vector<uint8_t> remapPixels(const SpriteSubFrame& frame,
                                            const std::array<RgbColor, 256>& oldPalette,
                                            const std::array<RgbColor, 256>& newPalette,
                                            SpriteTexFormat texFormat,
                                            DitherMode dither = DitherMode::None);
};

} // namespace gss
