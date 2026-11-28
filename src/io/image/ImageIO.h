#pragma once

#include "../../core/sprite/SpriteData.h"

#include <QImage>
#include <QString>
#include <QStringList>
#include <vector>

namespace gss {

enum class ImageFormat {
    Auto = 0,
    Png = 1,
    Bmp = 2,
    Tga = 3
};

struct ImageLoadResult {
    bool ok = false;
    QImage image;
    QString errorMessage;
};

struct SpriteSheetSliceOptions {
    int rows = 1;
    int columns = 1;
    int cellWidth = 0;  // 0 = auto from image / columns
    int cellHeight = 0; // 0 = auto from image / rows
    int offsetX = 0;
    int offsetY = 0;
    int spacingX = 0;
    int spacingY = 0;
    bool skipEmptyCells = false;
};

struct SpriteMetadataSidecar {
    bool ok = false;
    SpriteType type = SpriteType::VpParallel;
    SpriteTexFormat texFormat = SpriteTexFormat::AlphaTest;
    SpriteSyncType syncType = SpriteSyncType::Sync;
    float boundingRadius = 0.0f;
    float beamLength = 0.0f;
    struct FrameMeta {
        int originX = 0;
        int originY = 0;
        int width = 0;
        int height = 0;
        float interval = 0.1f;
        int groupIndex = -1; // -1 if single frame
    };
    std::vector<FrameMeta> frames;
    QString errorMessage;
};

class ImageIO {
public:
    static ImageFormat detectFormatFromExtension(const QString& filePath);
    static QString formatExtension(ImageFormat fmt);

    static ImageLoadResult loadImage(const QString& filePath);
    static bool saveImage(const QString& filePath,
                          const QImage& image,
                          ImageFormat format = ImageFormat::Auto,
                          QString* errorMessage = nullptr);

    static std::vector<QImage> sliceSpriteSheet(const QImage& sheet,
                                                const SpriteSheetSliceOptions& options);

    static QImage buildSpriteSheet(const std::vector<int>& flatFrameIndices,
                                   const SpriteData& sprite,
                                   int columns,
                                   int padding = 0,
                                   const QColor& background = Qt::transparent);

    static bool writeMetadataSidecar(const QString& jsonPath,
                                     const SpriteData& sprite,
                                     const std::vector<int>& exportedFrameIndices,
                                     QString* errorMessage = nullptr);

    static SpriteMetadataSidecar readMetadataSidecar(const QString& jsonPath);

    static QStringList naturalSortPaths(const QStringList& paths);
};

} // namespace gss
