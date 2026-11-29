#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "core/document/SpriteDocument.h"
#include "core/sprite/SpriteRenderer.h"
#include "editor/tools/DrawingTools.h"
#include "io/spr/SprReader.h"
#include "io/spr/SprWriter.h"

using namespace gss;

class TestDocument : public QObject {
    Q_OBJECT
private slots:
    void testFrameOperationsAndUndoRedo();
    void testInsertImportedFramesSelectsInsertedFrame();
    void testImageTransformsAndCrop();
    void testDrawingTools();
    void testFormatRendering();
    void testCustomColorsAndSavePaletteBaking();
    void testGroupFrameIntervalsStayValidAfterEdits();
    void testClipboardPreservesCustomOverlay();
    void testIndexAlphaSaveDoesNotDiscardCustomOverlay();
};

void TestDocument::testFrameOperationsAndUndoRedo() {
    SpriteDocument doc;
    QCOMPARE(doc.frameCount(), 1);
    QVERIFY(!doc.isModified());

    doc.addEmptyFrame(0);
    QCOMPARE(doc.frameCount(), 2);
    QVERIFY(doc.isModified());

    doc.duplicateFrame(1);
    QCOMPARE(doc.frameCount(), 3);

    doc.moveFrame(2, 0);
    QCOMPARE(doc.currentFrameIndex(), 0);

    doc.deleteFrames({1});
    QCOMPARE(doc.frameCount(), 2);

    doc.undoStack()->undo();
    QCOMPARE(doc.frameCount(), 3);

    while (doc.undoStack()->canUndo()) {
        doc.undoStack()->undo();
    }
    QCOMPARE(doc.frameCount(), 1);
    QVERIFY(!doc.isModified());
}

void TestDocument::testInsertImportedFramesSelectsInsertedFrame() {
    SpriteDocument doc;
    SpriteSubFrame importedFrame = *doc.currentFrame();
    importedFrame.pixels.assign(importedFrame.pixels.size(), uint8_t(42));

    doc.insertImportedFrames({importedFrame}, nullptr, false, 0,
                             QStringLiteral("Import Frame"));

    QCOMPARE(doc.frameCount(), 2);
    QCOMPARE(doc.currentFrameIndex(), 0);
    QCOMPARE(doc.currentFrame()->pixelAt(0, 0), uint8_t(42));
    QCOMPARE(doc.sprite().displayFrameAt(1)->pixelAt(0, 0), uint8_t(255));
}

void TestDocument::testImageTransformsAndCrop() {
    SpriteDocument doc(SpriteData::createEmpty(8, 6, SpriteTexFormat::AlphaTest));
    auto* sub = doc.currentFrameMutable();
    QVERIFY(sub != nullptr);

    std::vector<uint8_t> oldPx = sub->pixels;
    std::vector<uint8_t> newPx = sub->pixels;
    newPx[0] = 10; // top-left pixel
    doc.commitFramePixels(0, oldPx, newPx, QStringLiteral("Set pixel"));
    QCOMPARE(doc.currentFrame()->pixelAt(0, 0), uint8_t(10));

    doc.flipFrameHorizontal(0);
    QCOMPARE(doc.currentFrame()->pixelAt(7, 0), uint8_t(10));

    doc.flipFrameVertical(0);
    QCOMPARE(doc.currentFrame()->pixelAt(7, 5), uint8_t(10));

    doc.rotateFrame90CW(0);
    QCOMPARE(doc.currentFrame()->width, 6);
    QCOMPARE(doc.currentFrame()->height, 8);

    doc.cropFrameToRect(0, QRect(1, 1, 4, 4));
    QCOMPARE(doc.currentFrame()->width, 4);
    QCOMPARE(doc.currentFrame()->height, 4);
}

void TestDocument::testDrawingTools() {
    std::vector<uint8_t> px(16 * 16, 0);
    DrawingTools::drawRectangle(px, 16, 16, QRect(2, 2, 6, 6), 1, 5, false);
    QCOMPARE(px[2 * 16 + 2], uint8_t(5));
    QCOMPARE(px[4 * 16 + 4], uint8_t(0));

    DrawingTools::floodFill(px, 16, 16, QPoint(4, 4), 9);
    QCOMPARE(px[4 * 16 + 4], uint8_t(9));
    QCOMPARE(px[0], uint8_t(0));
}

void TestDocument::testFormatRendering() {
    SpriteData s = SpriteData::createEmpty(2, 2, SpriteTexFormat::AlphaTest);
    s.palette[10] = RgbColor{200, 100, 50};
    s.frames[0].subFrames[0].pixels = {10, 255, 10, 255};

    QImage img = SpriteRenderer::renderFrameToRgba(s.frames[0].subFrames[0], s, true);
    QCOMPARE(img.pixelColor(0, 0), QColor(200, 100, 50, 255));
    QCOMPARE(img.pixelColor(1, 0).alpha(), 0);

    s.texFormat = SpriteTexFormat::IndexAlpha;
    s.palette[255] = RgbColor{50, 150, 250};
    s.frames[0].subFrames[0].pixels = {0, 128, 255, 64};
    QImage ia = SpriteRenderer::renderFrameToRgba(s.frames[0].subFrames[0], s, true);
    QCOMPARE(ia.pixelColor(0, 0).alpha(), 0);
    QCOMPARE(ia.pixelColor(1, 0), QColor(50, 150, 250, 128));
}

void TestDocument::testCustomColorsAndSavePaletteBaking() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    // 1. Changing FG/BG colors to arbitrary non-palette RGB must NOT mutate or regenerate the palette
    SpriteDocument doc(SpriteData::createEmpty(8, 8, SpriteTexFormat::Normal));
    const auto originalPalette = doc.sprite().palette;
    const QColor customFg(17, 233, 91);
    const QColor customBg(219, 37, 173);

    doc.setPrimaryColor(customFg);
    doc.setSecondaryColor(customBg);
    QVERIFY(doc.hasCustomPrimaryColor());
    QVERIFY(doc.hasCustomSecondaryColor());
    QCOMPARE(doc.primaryColor(), customFg);
    QCOMPARE(doc.secondaryColor(), customBg);
    QCOMPARE(doc.sprite().palette, originalPalette);

    // 2. Drawing custom overlay pixels must NOT regenerate palette, yet renders exact custom colors
    std::vector<uint8_t> oldPx = doc.currentFrame()->pixels;
    std::vector<uint8_t> newPx = oldPx;
    QImage oldOv = doc.customOverlayAt(0);
    QImage newOv(8, 8, QImage::Format_RGBA8888);
    newOv.fill(Qt::transparent);
    DrawingTools::drawBrushStampWithOverlay(newPx, newOv, 8, 8, 2, 2, 1,
                                            doc.primaryColorIndex(), customFg);
    DrawingTools::drawBrushStampWithOverlay(newPx, newOv, 8, 8, 5, 5, 1,
                                            doc.secondaryColorIndex(), customBg);
    doc.commitFramePixels(0, oldPx, newPx, oldOv, newOv, QStringLiteral("Custom Stroke"));

    QCOMPARE(doc.sprite().palette, originalPalette);
    QVERIFY(doc.hasAnyCustomOverlays());
    QCOMPARE(doc.pixelDisplayColor(0, 2, 2), customFg);
    QCOMPARE(doc.pixelDisplayColor(0, 5, 5), customBg);

    // 3. Saving must automatically update the palette so the saved .spr contains the custom colors
    const QString path1 = tmp.filePath(QStringLiteral("custom_slots.spr"));
    QString err;
    QVERIFY2(doc.saveToFile(path1, &err), qPrintable(err));
    QVERIFY(!doc.hasAnyCustomOverlays());
    QVERIFY(!doc.hasCustomPrimaryColor());
    QVERIFY(!doc.hasCustomSecondaryColor());

    SprReadResult loaded1 = SprReader::readFromFile(path1);
    QVERIFY2(loaded1.ok, qPrintable(loaded1.errorMessage));
    const uint8_t savedIdxA = loaded1.sprite.frames[0].subFrames[0].pixelAt(2, 2);
    const uint8_t savedIdxB = loaded1.sprite.frames[0].subFrames[0].pixelAt(5, 5);
    QCOMPARE(loaded1.sprite.palette[savedIdxA], (RgbColor{17, 233, 91}));
    QCOMPARE(loaded1.sprite.palette[savedIdxB], (RgbColor{219, 37, 173}));

    // 4. Full-256 unique-slot sprite: saving when all 256 slots are used regenerates palette pinning custom color
    SpriteData fullData = SpriteData::createEmpty(16, 16, SpriteTexFormat::Normal);
    for (int i = 0; i < 256; ++i) {
        fullData.palette[i] = RgbColor{
            static_cast<uint8_t>(i),
            static_cast<uint8_t>((i * 3) & 0xFF),
            static_cast<uint8_t>((i * 7) & 0xFF)
        };
        fullData.frames[0].subFrames[0].pixels[i] = static_cast<uint8_t>(i);
    }
    SpriteDocument fullDoc(std::move(fullData));
    const QColor rareColor(12, 250, 211);
    fullDoc.setPrimaryColor(rareColor);
    QVERIFY(fullDoc.hasCustomPrimaryColor());

    std::vector<uint8_t> fOld = fullDoc.currentFrame()->pixels;
    std::vector<uint8_t> fNew = fOld;
    QImage fOvOld;
    QImage fOvNew;
    DrawingTools::drawBrushStampWithOverlay(fNew, fOvNew, 16, 16, 0, 0, 1,
                                            fullDoc.primaryColorIndex(), rareColor);
    fullDoc.commitFramePixels(0, fOld, fNew, fOvOld, fOvNew, QStringLiteral("Custom Full Palette"));

    const QString path2 = tmp.filePath(QStringLiteral("custom_full.spr"));
    QVERIFY2(fullDoc.saveToFile(path2, &err), qPrintable(err));
    QVERIFY(!fullDoc.hasAnyCustomOverlays());

    SprReadResult loaded2 = SprReader::readFromFile(path2);
    QVERIFY2(loaded2.ok, qPrintable(loaded2.errorMessage));
    const uint8_t rareSavedIdx = loaded2.sprite.frames[0].subFrames[0].pixelAt(0, 0);
    QCOMPARE(loaded2.sprite.palette[rareSavedIdx], (RgbColor{12, 250, 211}));
}

void TestDocument::testGroupFrameIntervalsStayValidAfterEdits() {
    SpriteData sprite = SpriteData::createEmpty(4, 4, SpriteTexFormat::Normal);
    sprite.frames.clear();

    SpriteFrameEntry group;
    group.type = SpriteFrameType::Group;
    for (float endpoint : {0.125f, 0.375f, 0.75f}) {
        SpriteSubFrame sub;
        sub.width = 4;
        sub.height = 4;
        sub.pixels.assign(16, 1);
        sub.interval = endpoint;
        group.subFrames.push_back(sub);
    }
    sprite.frames.push_back(group);

    SpriteDocument doc(sprite);
    QCOMPARE(doc.sprite().displayFrameDuration(0), 0.125f);
    QCOMPARE(doc.sprite().displayFrameDuration(1), 0.25f);
    QCOMPARE(doc.sprite().displayFrameDuration(2), 0.375f);

    doc.duplicateFrame(1);
    QCOMPARE(doc.sprite().frames[0].subFrames[2].interval, 0.625f);
    QCOMPARE(doc.sprite().frames[0].subFrames[3].interval, 1.0f);
    QVERIFY(SprWriter::serializeToBytes(doc.sprite()).ok);

    doc.deleteFrames({1});
    QCOMPARE(doc.sprite().frames[0].subFrames[1].interval, 0.375f);
    QCOMPARE(doc.sprite().frames[0].subFrames[2].interval, 0.75f);
    QVERIFY(SprWriter::serializeToBytes(doc.sprite()).ok);

    doc.moveFrame(0, 2);
    QCOMPARE(doc.sprite().frames[0].subFrames[0].interval, 0.25f);
    QCOMPARE(doc.sprite().frames[0].subFrames[1].interval, 0.625f);
    QCOMPARE(doc.sprite().frames[0].subFrames[2].interval, 0.75f);
    QVERIFY(SprWriter::serializeToBytes(doc.sprite()).ok);

    const SpriteSubFrame* editedFrame = doc.sprite().displayFrameAt(1);
    QVERIFY(editedFrame != nullptr);
    doc.updateFrameProperties(1, editedFrame->originX, editedFrame->originY,
                              0.5f, QStringLiteral("Edit Group Frame Duration"));
    QCOMPARE(doc.sprite().frames[0].subFrames[1].interval, 0.75f);
    QCOMPARE(doc.sprite().frames[0].subFrames[2].interval, 0.875f);
    QVERIFY(SprWriter::serializeToBytes(doc.sprite()).ok);
}

void TestDocument::testClipboardPreservesCustomOverlay() {
    SpriteDocument doc(SpriteData::createEmpty(8, 8, SpriteTexFormat::Normal));
    const QColor custom(23, 187, 91);
    std::vector<uint8_t> oldPixels = doc.currentFrame()->pixels;
    std::vector<uint8_t> newPixels = oldPixels;
    QImage oldOverlay;
    QImage newOverlay(8, 8, QImage::Format_RGBA8888);
    newOverlay.fill(Qt::transparent);
    DrawingTools::drawBrushStampWithOverlay(newPixels, newOverlay, 8, 8, 2, 2, 1,
                                            doc.primaryColorIndex(), custom);
    doc.commitFramePixels(0, oldPixels, newPixels, oldOverlay, newOverlay, QStringLiteral("Draw custom pixel"));

    doc.setSelectionRect(QRect(2, 2, 1, 1));
    const auto clip = doc.copySelection();
    QVERIFY(!clip.customOverlay.isNull());
    doc.pastePixels(clip, 5, 5);
    QCOMPARE(doc.pixelDisplayColor(0, 5, 5), custom);
}

void TestDocument::testIndexAlphaSaveDoesNotDiscardCustomOverlay() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    SpriteDocument doc(SpriteData::createEmpty(8, 8, SpriteTexFormat::IndexAlpha));
    const QColor custom(25, 190, 220);
    std::vector<uint8_t> oldPixels = doc.currentFrame()->pixels;
    std::vector<uint8_t> newPixels = oldPixels;
    QImage oldOverlay;
    QImage newOverlay(8, 8, QImage::Format_RGBA8888);
    newOverlay.fill(Qt::transparent);
    DrawingTools::drawBrushStampWithOverlay(newPixels, newOverlay, 8, 8, 2, 2, 1,
                                            doc.primaryColorIndex(), custom);
    doc.commitFramePixels(0, oldPixels, newPixels, oldOverlay, newOverlay, QStringLiteral("Draw custom pixel"));

    QString error;
    const QString path = tmp.filePath(QStringLiteral("indexalpha.spr"));
    QVERIFY(!doc.saveToFile(path, &error));
    QVERIFY(error.contains(QStringLiteral("SPR_INDEXALPHA")));
    QVERIFY(doc.hasAnyCustomOverlays());
}

QTEST_MAIN(TestDocument)
#include "test_document.moc"
