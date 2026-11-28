#pragma once

#include "SpriteData.h"
#include <QImage>

namespace gss {

class SpriteRenderer {
public:
    // Renders a frame into an RGBA8888 QImage according to GoldSrc texFormat semantics.
    // - SPR_NORMAL: opaque RGB from palette[idx]
    // - SPR_ADDITIVE: RGB from palette[idx], alpha = max(r, g, b) for previewing additive transparency
    //                 (or opaque if treatAdditiveAsTransparent == false)
    // - SPR_INDEXALPHA: RGB = palette[255], alpha = pixel index (0..255)
    // - SPR_ALPHTEST: index 255 => transparent (alpha 0), 0..254 => opaque RGB from palette[idx]
    static QImage renderFrameToRgba(const SpriteSubFrame& frame,
                                    const SpriteData& sprite,
                                    bool additiveAlphaPreview = true);

    // Renders a frame onto a solid background color (applying true additive blending when SPR_ADDITIVE).
    static QImage renderFrameOnBackground(const SpriteSubFrame& frame,
                                          const SpriteData& sprite,
                                          const QColor& background);

    // Renders a thumbnail scaled cleanly using nearest-neighbor into targetSize.
    static QImage renderThumbnail(const SpriteSubFrame& frame,
                                  const SpriteData& sprite,
                                  int targetSize);
};

} // namespace gss
