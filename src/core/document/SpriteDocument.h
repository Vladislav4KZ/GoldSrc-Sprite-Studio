#pragma once

#include "../history/UndoCommands.h"
#include "../palette/ColorQuantizer.h"
#include "../sprite/SpriteData.h"

#include <QColor>
#include <QImage>
#include <QList>
#include <QObject>
#include <QRect>
#include <QString>
#include <QUndoStack>
#include <optional>
#include <vector>

namespace gss {

class SpriteDocument : public QObject {
    Q_OBJECT
public:
    explicit SpriteDocument(QObject* parent = nullptr);
    explicit SpriteDocument(SpriteData data, const QString& filePath = {}, QObject* parent = nullptr);

    const SpriteData& sprite() const { return m_sprite; }
    QUndoStack* undoStack() { return &m_undoStack; }
    const QUndoStack* undoStack() const { return &m_undoStack; }

    QString filePath() const { return m_filePath; }
    void setFilePath(const QString& path);

    QString displayName() const;
    void setUntitledName(const QString& name);

    bool isModified() const { return !m_undoStack.isClean(); }
    void markClean() { m_undoStack.setClean(); emit cleanChanged(true); }

    int frameCount() const { return m_sprite.totalDisplayFrames(); }
    int currentFrameIndex() const { return m_currentFrame; }
    void setCurrentFrameIndex(int flatIndex);

    const SpriteSubFrame* currentFrame() const;
    SpriteSubFrame* currentFrameMutable();

    QList<int> selectedFrames() const { return m_selectedFrames; }
    void setSelectedFrames(const QList<int>& indices);

    uint8_t primaryColorIndex() const { return m_primaryColor; }
    uint8_t secondaryColorIndex() const { return m_secondaryColor; }
    QColor primaryColor() const;
    QColor secondaryColor() const;
    bool hasCustomPrimaryColor() const { return m_customPrimaryColor.has_value(); }
    bool hasCustomSecondaryColor() const { return m_customSecondaryColor.has_value(); }
    std::optional<RgbColor> customPrimaryRgb() const { return m_customPrimaryColor; }
    std::optional<RgbColor> customSecondaryRgb() const { return m_customSecondaryColor; }

    void setPrimaryColorIndex(uint8_t index);
    void setSecondaryColorIndex(uint8_t index);
    void setPrimaryColor(const QColor& color);
    void setSecondaryColor(const QColor& color);
    void swapPrimarySecondaryColors();

    // Custom un-indexed RGB overlay support (avoids regenerating palette on every color change / stroke)
    QImage customOverlayAt(int flatIndex) const;
    bool hasAnyCustomOverlays() const;
    QColor pixelDisplayColor(int flatIndex, int x, int y, bool* isTransparent = nullptr) const;
    QImage renderFrameRgba(int flatIndex, bool additiveAlphaPreview = true) const;
    QImage renderFrameOnBackground(int flatIndex, const QColor& background) const;
    QImage renderFrameThumbnail(int flatIndex, int targetSize) const;

    static QImage renderCompositeRgba(const SpriteSubFrame& frame,
                                      const SpriteData& sprite,
                                      const QImage& overlay,
                                      bool additiveAlphaPreview = true);
    static QImage renderCompositeOnBackground(const SpriteSubFrame& frame,
                                              const SpriteData& sprite,
                                              const QImage& overlay,
                                              const QColor& background);

    QRect selectionRect() const { return m_selectionRect; }
    void setSelectionRect(const QRect& rect);
    void clearSelection();
    void selectAll();

    // Document operations (undoable)
    void commitFramePixels(int flatIndex,
                           std::vector<uint8_t> oldPixels,
                           std::vector<uint8_t> newPixels,
                           const QString& actionText);

    void commitFramePixels(int flatIndex,
                           std::vector<uint8_t> oldPixels,
                           std::vector<uint8_t> newPixels,
                           QImage oldOverlay,
                           QImage newOverlay,
                           const QString& actionText);

    void setPaletteColor(int index, RgbColor newColor, const QString& actionText);
    void replacePalette(const std::array<RgbColor, 256>& newPalette,
                        bool remapExistingPixels,
                        DitherMode dither,
                        const QString& actionText);

    void regeneratePaletteFromContent(bool allFrames,
                                      DitherMode dither = DitherMode::None,
                                      const QString& actionText = QStringLiteral("Generate Palette"));

    void updateSpriteMetadata(SpriteType type,
                              SpriteTexFormat texFormat,
                              SpriteSyncType syncType,
                              float boundingRadius,
                              int32_t maxWidth,
                              int32_t maxHeight,
                              float beamLength,
                              const QString& actionText);

    void updateFrameProperties(int flatIndex,
                               int32_t originX,
                               int32_t originY,
                               float interval,
                               const QString& actionText);

    void addEmptyFrame(int insertAfterFlatIndex = -1);
    void duplicateFrame(int flatIndex);
    void deleteFrames(const QList<int>& flatIndices);
    void moveFrame(int fromFlatIndex, int toFlatIndex);
    void insertImportedFrames(const std::vector<SpriteSubFrame>& frames,
                              const std::array<RgbColor, 256>* optionalNewPalette = nullptr,
                              bool remapExisting = false,
                              int insertAtFlatIndex = -1,
                              const QString& actionText = QStringLiteral("Import Frames"));

    // Image / frame transformations
    void flipFrameHorizontal(int flatIndex);
    void flipFrameVertical(int flatIndex);
    void rotateFrame90CW(int flatIndex);
    void rotateFrame90CCW(int flatIndex);
    void rotateFrame180(int flatIndex);
    void resizeFrameCanvas(int flatIndex, int newWidth, int newHeight, int anchorX, int anchorY, uint8_t fillIdx);
    void scaleFrameImage(int flatIndex, int newWidth, int newHeight, bool smooth = false);
    void cropFrameToRect(int flatIndex, const QRect& rect);
    void clearSelectionPixels();

    // Clipboard helpers (indexed pixel block)
    struct IndexedClipboardData {
        bool valid = false;
        int width = 0;
        int height = 0;
        std::vector<uint8_t> pixels;
        std::array<RgbColor, 256> palette{};
        QImage customOverlay;
    };
    IndexedClipboardData copySelection() const;
    IndexedClipboardData cutSelection();
    void pastePixels(const IndexedClipboardData& clip, int dstX = 0, int dstY = 0);

    // Direct mutators invoked by QUndoCommand
    void applyFramePixelsDirect(int flatIndex, const std::vector<uint8_t>& pixels);
    void applyFramePixelsAndOverlayDirect(int flatIndex,
                                          const std::vector<uint8_t>& pixels,
                                          const QImage& overlay);
    void applyPaletteColorDirect(int index, RgbColor color);
    void applySpriteSnapshotDirect(const SpriteData& data,
                                   int frameIndex,
                                   ReplaceSpriteStateCommand::Scope scope);
    void applySpriteSnapshotDirect(const SpriteData& data,
                                   int frameIndex,
                                   const CustomOverlayMap& overlays,
                                   ReplaceSpriteStateCommand::Scope scope);

    // Save / Revert
    bool saveToFile(const QString& filePath, QString* errorMessage = nullptr);
    bool reloadFromFile(QString* errorMessage = nullptr);

signals:
    void filePathChanged(const QString& newPath);
    void cleanChanged(bool isClean);
    void currentFrameChanged(int flatIndex);
    void selectedFramesChanged(const QList<int>& indices);
    void framePixelsChanged(int flatIndex);
    void frameListChanged();
    void paletteChanged();
    void metadataChanged();
    void activeColorsChanged(uint8_t primary, uint8_t secondary);
    void selectionChanged(const QRect& rect);

private:
    static int findExactPaletteIndex(const RgbColor& color,
                                     const std::array<RgbColor, 256>& palette,
                                     SpriteTexFormat fmt);
    void refreshActiveColorBindings();
    bool ensurePaletteCoversCustomColorsForSave(QString* errorMessage);

    SpriteData m_sprite;
    CustomOverlayMap m_customOverlays;
    QUndoStack m_undoStack;
    QString m_filePath;
    QString m_untitledName = QStringLiteral("Untitled.spr");
    int m_currentFrame = 0;
    QList<int> m_selectedFrames{0};
    uint8_t m_primaryColor = 15;
    uint8_t m_secondaryColor = 255;
    std::optional<RgbColor> m_customPrimaryColor;
    std::optional<RgbColor> m_customSecondaryColor;
    QRect m_selectionRect;
};

} // namespace gss
