#include "ColorQuantizer.h"
#include "PaletteUtils.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace gss {

namespace {

struct ColorBox {
    std::vector<uint32_t> colors; // packed 0xRRGGBB
    uint8_t minR = 255, maxR = 0;
    uint8_t minG = 255, maxG = 0;
    uint8_t minB = 255, maxB = 0;

    void updateBounds() {
        minR = minG = minB = 255;
        maxR = maxG = maxB = 0;
        for (uint32_t c : colors) {
            const uint8_t r = static_cast<uint8_t>((c >> 16) & 0xFF);
            const uint8_t g = static_cast<uint8_t>((c >> 8) & 0xFF);
            const uint8_t b = static_cast<uint8_t>(c & 0xFF);
            minR = std::min(minR, r);
            maxR = std::max(maxR, r);
            minG = std::min(minG, g);
            maxG = std::max(maxG, g);
            minB = std::min(minB, b);
            maxB = std::max(maxB, b);
        }
    }

    int largestRange() const {
        return std::max({static_cast<int>(maxR - minR),
                         static_cast<int>(maxG - minG),
                         static_cast<int>(maxB - minB)});
    }

    int dominantChannel() const {
        const int dr = maxR - minR;
        const int dg = maxG - minG;
        const int db = maxB - minB;
        if (dg >= dr && dg >= db) return 1;
        if (dr >= dg && dr >= db) return 0;
        return 2;
    }

    RgbColor averageColor(const std::unordered_map<uint32_t, uint64_t>& counts) const {
        uint64_t sumR = 0, sumG = 0, sumB = 0, total = 0;
        for (uint32_t c : colors) {
            const uint64_t w = counts.at(c);
            sumR += ((c >> 16) & 0xFF) * w;
            sumG += ((c >> 8) & 0xFF) * w;
            sumB += (c & 0xFF) * w;
            total += w;
        }
        if (total == 0) {
            return RgbColor{0, 0, 0};
        }
        return RgbColor{
            static_cast<uint8_t>(sumR / total),
            static_cast<uint8_t>(sumG / total),
            static_cast<uint8_t>(sumB / total)
        };
    }
};

bool isChromaMatch(uint8_t r, uint8_t g, uint8_t b, const QuantizeOptions& opt) {
    if (!opt.useChromaKey) {
        return false;
    }
    const int dr = std::abs(static_cast<int>(r) - opt.chromaKeyColor.red());
    const int dg = std::abs(static_cast<int>(g) - opt.chromaKeyColor.green());
    const int db = std::abs(static_cast<int>(b) - opt.chromaKeyColor.blue());
    return dr <= opt.chromaTolerance && dg <= opt.chromaTolerance && db <= opt.chromaTolerance;
}

} // namespace

std::array<RgbColor, 256> ColorQuantizer::generatePalette(const std::vector<QImage>& images,
                                                          int maxColors,
                                                          int alphaThreshold,
                                                          const std::vector<RgbColor>& pinnedColors) {
    maxColors = std::clamp(maxColors, 1, 256);
    std::unordered_map<uint32_t, uint64_t> counts;

    for (const QImage& raw : images) {
        if (raw.isNull()) continue;
        QImage img = raw.convertToFormat(QImage::Format_RGBA8888);
        for (int y = 0; y < img.height(); ++y) {
            const uint8_t* line = img.constScanLine(y);
            for (int x = 0; x < img.width(); ++x) {
                const uint8_t r = line[x * 4 + 0];
                const uint8_t g = line[x * 4 + 1];
                const uint8_t b = line[x * 4 + 2];
                const uint8_t a = line[x * 4 + 3];
                if (a < alphaThreshold) {
                    continue;
                }
                const uint32_t key = (static_cast<uint32_t>(r) << 16) |
                                     (static_cast<uint32_t>(g) << 8) |
                                     static_cast<uint32_t>(b);
                counts[key] += 1;
            }
        }
    }

    // Deduplicate pinned colors (excluding any exceeding maxColors)
    std::vector<uint32_t> uniquePinned;
    uniquePinned.reserve(pinnedColors.size());
    for (const RgbColor& c : pinnedColors) {
        const uint32_t key = (static_cast<uint32_t>(c.r) << 16) |
                             (static_cast<uint32_t>(c.g) << 8) |
                             static_cast<uint32_t>(c.b);
        if (std::find(uniquePinned.begin(), uniquePinned.end(), key) == uniquePinned.end()) {
            uniquePinned.push_back(key);
            if (static_cast<int>(uniquePinned.size()) >= maxColors) break;
        }
    }

    std::array<RgbColor, 256> result = PaletteUtils::createDefaultPalette();
    if (counts.empty() && uniquePinned.empty()) {
        return result;
    }

    auto keyToRgb = [](uint32_t key) {
        return RgbColor{
            static_cast<uint8_t>((key >> 16) & 0xFF),
            static_cast<uint8_t>((key >> 8) & 0xFF),
            static_cast<uint8_t>(key & 0xFF)
        };
    };

    // Place pinned colors first so they are always preserved
    int outIdx = 0;
    for (uint32_t key : uniquePinned) {
        if (outIdx >= maxColors) break;
        result[outIdx++] = keyToRgb(key);
        counts.erase(key);
    }

    const int remainingSlots = maxColors - outIdx;
    if (remainingSlots <= 0 || counts.empty()) {
        for (; outIdx < maxColors; ++outIdx) {
            result[outIdx] = RgbColor{0, 0, 0};
        }
        return result;
    }

    // If remaining unique colors already fit within remainingSlots, copy directly
    if (static_cast<int>(counts.size()) <= remainingSlots) {
        for (const auto& [key, _] : counts) {
            result[outIdx++] = keyToRgb(key);
        }
        for (; outIdx < maxColors; ++outIdx) {
            result[outIdx] = RgbColor{0, 0, 0};
        }
        return result;
    }

    ColorBox initial;
    initial.colors.reserve(counts.size());
    for (const auto& [key, _] : counts) {
        initial.colors.push_back(key);
    }
    initial.updateBounds();

    std::vector<ColorBox> boxes;
    boxes.reserve(static_cast<size_t>(remainingSlots));
    boxes.push_back(std::move(initial));

    while (static_cast<int>(boxes.size()) < remainingSlots) {
        int splitIdx = -1;
        int bestScore = -1;
        for (int i = 0; i < static_cast<int>(boxes.size()); ++i) {
            if (boxes[i].colors.size() < 2) continue;
            const int range = boxes[i].largestRange();
            if (range > bestScore) {
                bestScore = range;
                splitIdx = i;
            }
        }
        if (splitIdx < 0 || bestScore <= 0) {
            break;
        }

        ColorBox box = std::move(boxes[splitIdx]);
        boxes.erase(boxes.begin() + splitIdx);

        const int ch = box.dominantChannel();
        std::sort(box.colors.begin(), box.colors.end(), [ch](uint32_t a, uint32_t b) {
            const int shift = (2 - ch) * 8;
            return ((a >> shift) & 0xFF) < ((b >> shift) & 0xFF);
        });

        const size_t mid = box.colors.size() / 2;
        ColorBox left;
        ColorBox right;
        left.colors.assign(box.colors.begin(), box.colors.begin() + static_cast<ptrdiff_t>(mid));
        right.colors.assign(box.colors.begin() + static_cast<ptrdiff_t>(mid), box.colors.end());
        left.updateBounds();
        right.updateBounds();
        boxes.push_back(std::move(left));
        boxes.push_back(std::move(right));
    }

    for (size_t i = 0; i < boxes.size() && outIdx < maxColors; ++i) {
        result[outIdx++] = boxes[i].averageColor(counts);
    }
    for (; outIdx < maxColors; ++outIdx) {
        result[outIdx] = RgbColor{0, 0, 0};
    }

    return result;
}

QuantizedFrameResult ColorQuantizer::quantizeImage(const QImage& sourceImage,
                                                   const QuantizeOptions& options,
                                                   int originX,
                                                   int originY,
                                                   float interval) {
    QuantizedFrameResult out;
    if (sourceImage.isNull()) {
        return out;
    }

    QImage img = sourceImage.convertToFormat(QImage::Format_RGBA8888);
    const int w = img.width();
    const int h = img.height();

    out.frame.width = w;
    out.frame.height = h;
    out.frame.originX = originX;
    out.frame.originY = originY;
    out.frame.interval = interval;
    out.frame.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    // Special handling for SPR_INDEXALPHA: pixel index encodes alpha (0..255), palette[255] encodes tint color
    if (options.targetFormat == SpriteTexFormat::IndexAlpha) {
        if (options.useCustomPalette) {
            out.palette = options.customPalette;
        } else {
            for (int i = 0; i < 256; ++i) {
                out.palette[i] = RgbColor{
                    static_cast<uint8_t>(i),
                    static_cast<uint8_t>(i),
                    static_cast<uint8_t>(i)
                };
            }
            if (options.autoDetectIndexAlphaTint) {
                uint64_t sr = 0, sg = 0, sb = 0, weightSum = 0;
                for (int y = 0; y < h; ++y) {
                    const uint8_t* line = img.constScanLine(y);
                    for (int x = 0; x < w; ++x) {
                        const uint8_t a = line[x * 4 + 3];
                        if (a > 8) {
                            sr += static_cast<uint64_t>(line[x * 4 + 0]) * a;
                            sg += static_cast<uint64_t>(line[x * 4 + 1]) * a;
                            sb += static_cast<uint64_t>(line[x * 4 + 2]) * a;
                            weightSum += a;
                        }
                    }
                }
                if (weightSum > 0) {
                    out.palette[255] = RgbColor{
                        static_cast<uint8_t>(sr / weightSum),
                        static_cast<uint8_t>(sg / weightSum),
                        static_cast<uint8_t>(sb / weightSum)
                    };
                } else {
                    out.palette[255] = RgbColor{
                        static_cast<uint8_t>(options.indexAlphaTint.red()),
                        static_cast<uint8_t>(options.indexAlphaTint.green()),
                        static_cast<uint8_t>(options.indexAlphaTint.blue())
                    };
                }
            } else {
                out.palette[255] = RgbColor{
                    static_cast<uint8_t>(options.indexAlphaTint.red()),
                    static_cast<uint8_t>(options.indexAlphaTint.green()),
                    static_cast<uint8_t>(options.indexAlphaTint.blue())
                };
            }
        }

        // Check if source has meaningful alpha channel; if fully opaque, use luminance as alpha
        bool hasAlphaVariation = false;
        for (int y = 0; y < h && !hasAlphaVariation; ++y) {
            const uint8_t* line = img.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                if (line[x * 4 + 3] < 250) {
                    hasAlphaVariation = true;
                    break;
                }
            }
        }

        for (int y = 0; y < h; ++y) {
            const uint8_t* line = img.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                const uint8_t r = line[x * 4 + 0];
                const uint8_t g = line[x * 4 + 1];
                const uint8_t b = line[x * 4 + 2];
                const uint8_t a = line[x * 4 + 3];
                const uint8_t alphaVal = hasAlphaVariation
                    ? a
                    : static_cast<uint8_t>((static_cast<int>(r) * 77 + static_cast<int>(g) * 150 + static_cast<int>(b) * 29) >> 8);
                out.frame.pixels[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = alphaVal;
            }
        }
        return out;
    }

    const bool isAlphaTest = (options.targetFormat == SpriteTexFormat::AlphaTest);
    const int maxSearchColors = isAlphaTest ? 255 : 256;

    if (options.useCustomPalette) {
        out.palette = options.customPalette;
    } else {
        out.palette = generatePalette({img}, maxSearchColors, options.alphaThreshold);
        if (isAlphaTest) {
            out.palette[255] = RgbColor{
                static_cast<uint8_t>(options.chromaKeyColor.red()),
                static_cast<uint8_t>(options.chromaKeyColor.green()),
                static_cast<uint8_t>(options.chromaKeyColor.blue())
            };
        }
    }

    // Floating point error buffer for Floyd-Steinberg dithering
    std::vector<float> errR(static_cast<size_t>(w) * static_cast<size_t>(h), 0.0f);
    std::vector<float> errG(static_cast<size_t>(w) * static_cast<size_t>(h), 0.0f);
    std::vector<float> errB(static_cast<size_t>(w) * static_cast<size_t>(h), 0.0f);
    std::vector<bool> transparentMask(static_cast<size_t>(w) * static_cast<size_t>(h), false);

    for (int y = 0; y < h; ++y) {
        const uint8_t* line = img.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            const uint8_t r = line[x * 4 + 0];
            const uint8_t g = line[x * 4 + 1];
            const uint8_t b = line[x * 4 + 2];
            const uint8_t a = line[x * 4 + 3];

            if (isAlphaTest && (a < options.alphaThreshold || isChromaMatch(r, g, b, options))) {
                transparentMask[idx] = true;
            } else if (options.targetFormat == SpriteTexFormat::Additive && a < 255) {
                // Pre-multiply additive RGB by source alpha
                errR[idx] = static_cast<float>(r) * (static_cast<float>(a) / 255.0f);
                errG[idx] = static_cast<float>(g) * (static_cast<float>(a) / 255.0f);
                errB[idx] = static_cast<float>(b) * (static_cast<float>(a) / 255.0f);
            } else {
                errR[idx] = static_cast<float>(r);
                errG[idx] = static_cast<float>(g);
                errB[idx] = static_cast<float>(b);
            }
        }
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (transparentMask[idx]) {
                out.frame.pixels[idx] = 255;
                continue;
            }

            const RgbColor target{
                static_cast<uint8_t>(std::clamp(std::lround(errR[idx]), 0L, 255L)),
                static_cast<uint8_t>(std::clamp(std::lround(errG[idx]), 0L, 255L)),
                static_cast<uint8_t>(std::clamp(std::lround(errB[idx]), 0L, 255L))
            };

            const uint8_t palIdx = PaletteUtils::findNearestColor(
                target, out.palette, maxSearchColors, isAlphaTest ? 255 : -1);
            out.frame.pixels[idx] = palIdx;

            if (options.dither == DitherMode::FloydSteinberg) {
                const RgbColor chosen = out.palette[palIdx];
                const float dr = static_cast<float>(target.r) - static_cast<float>(chosen.r);
                const float dg = static_cast<float>(target.g) - static_cast<float>(chosen.g);
                const float db = static_cast<float>(target.b) - static_cast<float>(chosen.b);

                auto distribute = [&](int nx, int ny, float factor) {
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) return;
                    const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                    if (transparentMask[nIdx]) return;
                    errR[nIdx] = std::clamp(errR[nIdx] + dr * factor, 0.0f, 255.0f);
                    errG[nIdx] = std::clamp(errG[nIdx] + dg * factor, 0.0f, 255.0f);
                    errB[nIdx] = std::clamp(errB[nIdx] + db * factor, 0.0f, 255.0f);
                };

                distribute(x + 1, y,     7.0f / 16.0f);
                distribute(x - 1, y + 1, 3.0f / 16.0f);
                distribute(x,     y + 1, 5.0f / 16.0f);
                distribute(x + 1, y + 1, 1.0f / 16.0f);
            }
        }
    }

    return out;
}

std::vector<uint8_t> ColorQuantizer::remapPixels(const SpriteSubFrame& frame,
                                                 const std::array<RgbColor, 256>& oldPalette,
                                                 const std::array<RgbColor, 256>& newPalette,
                                                 SpriteTexFormat texFormat,
                                                 DitherMode dither) {
    if (!frame.isValid()) {
        return {};
    }
    if (texFormat == SpriteTexFormat::IndexAlpha) {
        return frame.pixels;
    }

    const int w = frame.width;
    const int h = frame.height;
    const bool isAlphaTest = (texFormat == SpriteTexFormat::AlphaTest);
    const int maxColors = isAlphaTest ? 255 : 256;

    if (dither == DitherMode::None) {
        std::array<uint8_t, 256> lut{};
        for (int i = 0; i < 256; ++i) {
            if (isAlphaTest && i == 255) {
                lut[i] = 255;
            } else {
                lut[i] = PaletteUtils::findNearestColor(oldPalette[i], newPalette, maxColors, isAlphaTest ? 255 : -1);
            }
        }
        std::vector<uint8_t> out(frame.pixels.size());
        for (size_t i = 0; i < frame.pixels.size(); ++i) {
            out[i] = lut[frame.pixels[i]];
        }
        return out;
    }

    QImage temp(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y) {
        uint8_t* dst = temp.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const uint8_t idx = frame.pixelAt(x, y);
            const RgbColor c = oldPalette[idx];
            dst[x * 4 + 0] = c.r;
            dst[x * 4 + 1] = c.g;
            dst[x * 4 + 2] = c.b;
            dst[x * 4 + 3] = (isAlphaTest && idx == 255) ? 0 : 255;
        }
    }

    QuantizeOptions opt;
    opt.targetFormat = texFormat;
    opt.dither = dither;
    opt.useCustomPalette = true;
    opt.customPalette = newPalette;
    return quantizeImage(temp, opt, frame.originX, frame.originY, frame.interval).frame.pixels;
}

} // namespace gss
