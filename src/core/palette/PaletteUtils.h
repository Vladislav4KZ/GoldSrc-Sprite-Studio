#pragma once

#include "../sprite/SpriteData.h"

#include <QString>
#include <array>

namespace gss {

struct PaletteLoadResult {
    bool ok = false;
    std::array<RgbColor, 256> palette{};
    uint16_t colorCount = 256;
    QString errorMessage;
};

class PaletteUtils {
public:
    // Creates a balanced 256-color default palette (16 grayscale + 6x6x6 RGB cube + 24 accent shades).
    static std::array<RgbColor, 256> createDefaultPalette();

    // Loads JASC-PAL, RIFF .pal, raw 768-byte .pal, Adobe .act (768/772 bytes), or GIMP .gpl
    static PaletteLoadResult loadPaletteFile(const QString& filePath);

    // Saves palette to JASC-PAL (.pal), GIMP (.gpl), Adobe (.act), or raw 768-byte binary
    static bool savePaletteFile(const QString& filePath,
                                const std::array<RgbColor, 256>& palette,
                                QString* errorMessage = nullptr);

    // Extracts a 256-entry palette from a sprite's colors or generates one from a QImage
    static uint8_t findNearestColor(const RgbColor& color,
                                      const std::array<RgbColor, 256>& palette,
                                      int maxSearchColors = 256,
                                      int skipIndex = -1);
};

} // namespace gss
