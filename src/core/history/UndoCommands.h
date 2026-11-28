#pragma once

#include "../sprite/SpriteData.h"

#include <QImage>
#include <QUndoCommand>
#include <map>
#include <vector>

namespace gss {

class SpriteDocument;

using CustomOverlayMap = std::map<int, QImage>;

class EditFramePixelsCommand : public QUndoCommand {
public:
    EditFramePixelsCommand(SpriteDocument* doc,
                           int flatFrameIndex,
                           std::vector<uint8_t> oldPixels,
                           std::vector<uint8_t> newPixels,
                           const QString& text,
                           QUndoCommand* parent = nullptr);

    EditFramePixelsCommand(SpriteDocument* doc,
                           int flatFrameIndex,
                           std::vector<uint8_t> oldPixels,
                           std::vector<uint8_t> newPixels,
                           QImage oldOverlay,
                           QImage newOverlay,
                           const QString& text,
                           QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:
    SpriteDocument* m_doc = nullptr;
    int m_flatIndex = 0;
    std::vector<uint8_t> m_oldPixels;
    std::vector<uint8_t> m_newPixels;
    QImage m_oldOverlay;
    QImage m_newOverlay;
    bool m_hasOverlayData = false;
    bool m_firstRedo = true;
};

class EditPaletteEntryCommand : public QUndoCommand {
public:
    EditPaletteEntryCommand(SpriteDocument* doc,
                            int colorIndex,
                            RgbColor oldColor,
                            RgbColor newColor,
                            const QString& text,
                            QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    int id() const override { return 1002; }
    bool mergeWith(const QUndoCommand* other) override;

private:
    SpriteDocument* m_doc = nullptr;
    int m_index = 0;
    RgbColor m_oldColor{};
    RgbColor m_newColor{};
};

class ReplaceSpriteStateCommand : public QUndoCommand {
public:
    enum class Scope {
        Full,
        MetadataOnly,
        PaletteOnly,
        FrameList,
        CurrentFrameGeometry
    };

    ReplaceSpriteStateCommand(SpriteDocument* doc,
                              SpriteData beforeData,
                              int beforeFrameIndex,
                              SpriteData afterData,
                              int afterFrameIndex,
                              Scope scope,
                              const QString& text,
                              QUndoCommand* parent = nullptr);

    ReplaceSpriteStateCommand(SpriteDocument* doc,
                              SpriteData beforeData,
                              int beforeFrameIndex,
                              CustomOverlayMap beforeOverlays,
                              SpriteData afterData,
                              int afterFrameIndex,
                              CustomOverlayMap afterOverlays,
                              Scope scope,
                              const QString& text,
                              QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:
    SpriteDocument* m_doc = nullptr;
    SpriteData m_before;
    int m_beforeFrame = 0;
    CustomOverlayMap m_beforeOverlays;
    SpriteData m_after;
    int m_afterFrame = 0;
    CustomOverlayMap m_afterOverlays;
    bool m_hasOverlays = false;
    Scope m_scope = Scope::Full;
};

} // namespace gss
