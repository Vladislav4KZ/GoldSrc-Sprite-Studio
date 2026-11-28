#include "UndoCommands.h"
#include "../document/SpriteDocument.h"

namespace gss {

EditFramePixelsCommand::EditFramePixelsCommand(SpriteDocument* doc,
                                               int flatFrameIndex,
                                               std::vector<uint8_t> oldPixels,
                                               std::vector<uint8_t> newPixels,
                                               const QString& text,
                                               QUndoCommand* parent)
    : QUndoCommand(text, parent),
      m_doc(doc),
      m_flatIndex(flatFrameIndex),
      m_oldPixels(std::move(oldPixels)),
      m_newPixels(std::move(newPixels)) {}

EditFramePixelsCommand::EditFramePixelsCommand(SpriteDocument* doc,
                                               int flatFrameIndex,
                                               std::vector<uint8_t> oldPixels,
                                               std::vector<uint8_t> newPixels,
                                               QImage oldOverlay,
                                               QImage newOverlay,
                                               const QString& text,
                                               QUndoCommand* parent)
    : QUndoCommand(text, parent),
      m_doc(doc),
      m_flatIndex(flatFrameIndex),
      m_oldPixels(std::move(oldPixels)),
      m_newPixels(std::move(newPixels)),
      m_oldOverlay(std::move(oldOverlay)),
      m_newOverlay(std::move(newOverlay)),
      m_hasOverlayData(true) {}

void EditFramePixelsCommand::undo() {
    if (m_hasOverlayData) {
        m_doc->applyFramePixelsAndOverlayDirect(m_flatIndex, m_oldPixels, m_oldOverlay);
    } else {
        m_doc->applyFramePixelsDirect(m_flatIndex, m_oldPixels);
    }
}

void EditFramePixelsCommand::redo() {
    if (m_firstRedo) {
        m_firstRedo = false;
    }
    if (m_hasOverlayData) {
        m_doc->applyFramePixelsAndOverlayDirect(m_flatIndex, m_newPixels, m_newOverlay);
    } else {
        m_doc->applyFramePixelsDirect(m_flatIndex, m_newPixels);
    }
}

EditPaletteEntryCommand::EditPaletteEntryCommand(SpriteDocument* doc,
                                                 int colorIndex,
                                                 RgbColor oldColor,
                                                 RgbColor newColor,
                                                 const QString& text,
                                                 QUndoCommand* parent)
    : QUndoCommand(text, parent),
      m_doc(doc),
      m_index(colorIndex),
      m_oldColor(oldColor),
      m_newColor(newColor) {}

void EditPaletteEntryCommand::undo() {
    m_doc->applyPaletteColorDirect(m_index, m_oldColor);
}

void EditPaletteEntryCommand::redo() {
    m_doc->applyPaletteColorDirect(m_index, m_newColor);
}

bool EditPaletteEntryCommand::mergeWith(const QUndoCommand* other) {
    if (other->id() != id()) return false;
    const auto* rhs = static_cast<const EditPaletteEntryCommand*>(other);
    if (rhs->m_doc != m_doc || rhs->m_index != m_index) return false;
    m_newColor = rhs->m_newColor;
    return true;
}

ReplaceSpriteStateCommand::ReplaceSpriteStateCommand(SpriteDocument* doc,
                                                     SpriteData beforeData,
                                                     int beforeFrameIndex,
                                                     SpriteData afterData,
                                                     int afterFrameIndex,
                                                     Scope scope,
                                                     const QString& text,
                                                     QUndoCommand* parent)
    : QUndoCommand(text, parent),
      m_doc(doc),
      m_before(std::move(beforeData)),
      m_beforeFrame(beforeFrameIndex),
      m_after(std::move(afterData)),
      m_afterFrame(afterFrameIndex),
      m_scope(scope) {}

ReplaceSpriteStateCommand::ReplaceSpriteStateCommand(SpriteDocument* doc,
                                                     SpriteData beforeData,
                                                     int beforeFrameIndex,
                                                     CustomOverlayMap beforeOverlays,
                                                     SpriteData afterData,
                                                     int afterFrameIndex,
                                                     CustomOverlayMap afterOverlays,
                                                     Scope scope,
                                                     const QString& text,
                                                     QUndoCommand* parent)
    : QUndoCommand(text, parent),
      m_doc(doc),
      m_before(std::move(beforeData)),
      m_beforeFrame(beforeFrameIndex),
      m_beforeOverlays(std::move(beforeOverlays)),
      m_after(std::move(afterData)),
      m_afterFrame(afterFrameIndex),
      m_afterOverlays(std::move(afterOverlays)),
      m_hasOverlays(true),
      m_scope(scope) {}

void ReplaceSpriteStateCommand::undo() {
    if (m_hasOverlays) {
        m_doc->applySpriteSnapshotDirect(m_before, m_beforeFrame, m_beforeOverlays, m_scope);
    } else {
        m_doc->applySpriteSnapshotDirect(m_before, m_beforeFrame, m_scope);
    }
}

void ReplaceSpriteStateCommand::redo() {
    if (m_hasOverlays) {
        m_doc->applySpriteSnapshotDirect(m_after, m_afterFrame, m_afterOverlays, m_scope);
    } else {
        m_doc->applySpriteSnapshotDirect(m_after, m_afterFrame, m_scope);
    }
}

} // namespace gss
