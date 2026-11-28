#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "core/sprite/SpriteData.h"
#include "io/image/ImageIO.h"
#include "io/image/TgaCodec.h"

using namespace gss;

class TestImage : public QObject {
    Q_OBJECT
private slots:
    void testPngBmpTgaRoundTrip();
    void testTgaUncompressedAndCorrupted();
    void testTgaAlphaAttributeBits();
    void testSpriteSheetSlicingAndBuilding();
    void testMetadataSidecarRoundTrip();
};

void TestImage::testPngBmpTgaRoundTrip() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    QImage img(16, 16, QImage::Format_RGBA8888);
    img.fill(Qt::transparent);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            img.setPixelColor(x, y, QColor(x * 16, y * 16, 128, (x + y) % 2 == 0 ? 255 : 180));
        }
    }

    QString err;
    const QString pngPath = tmp.filePath(QStringLiteral("out.png"));
    const QString bmpPath = tmp.filePath(QStringLiteral("out.bmp"));
    const QString tgaPath = tmp.filePath(QStringLiteral("out.tga"));

    QVERIFY2(ImageIO::saveImage(pngPath, img, ImageFormat::Png, &err), qPrintable(err));
    QVERIFY2(ImageIO::saveImage(bmpPath, img, ImageFormat::Bmp, &err), qPrintable(err));
    QVERIFY2(ImageIO::saveImage(tgaPath, img, ImageFormat::Tga, &err), qPrintable(err));

    const ImageLoadResult pngIn = ImageIO::loadImage(pngPath);
    const ImageLoadResult bmpIn = ImageIO::loadImage(bmpPath);
    const ImageLoadResult tgaIn = ImageIO::loadImage(tgaPath);

    QVERIFY2(pngIn.ok, qPrintable(pngIn.errorMessage));
    QVERIFY2(bmpIn.ok, qPrintable(bmpIn.errorMessage));
    QVERIFY2(tgaIn.ok, qPrintable(tgaIn.errorMessage));

    QCOMPARE(pngIn.image.size(), QSize(16, 16));
    QCOMPARE(bmpIn.image.size(), QSize(16, 16));
    QCOMPARE(tgaIn.image.size(), QSize(16, 16));

    // Lossless pixel check for PNG and TGA
    QCOMPARE(pngIn.image.pixelColor(5, 7), img.pixelColor(5, 7));
    QCOMPARE(tgaIn.image.pixelColor(5, 7), img.pixelColor(5, 7));
    QCOMPARE(tgaIn.image.pixelColor(4, 7).alpha(), 180);
}

void TestImage::testTgaUncompressedAndCorrupted() {
    QImage img(8, 8, QImage::Format_RGBA8888);
    img.fill(QColor(220, 40, 80, 255));

    const QByteArray rawTga = TgaCodec::encodeToBytes(img, false);
    QVERIFY(!rawTga.isEmpty());
    const TgaDecodeResult dec = TgaCodec::decodeFromBytes(rawTga);
    QVERIFY2(dec.ok, qPrintable(dec.errorMessage));
    QCOMPARE(dec.image.pixelColor(3, 3), QColor(220, 40, 80, 255));

    // Corrupted / truncated TGA
    QVERIFY(!TgaCodec::decodeFromBytes(rawTga.left(10)).ok);
    QVERIFY(!TgaCodec::decodeFromBytes(rawTga.left(24)).ok);
}

void TestImage::testTgaAlphaAttributeBits() {
    QByteArray tga(22, '\0');
    tga[2] = 2;       // Uncompressed true-color image.
    tga[12] = 1;      // Width = 1.
    tga[14] = 1;      // Height = 1.
    tga[16] = 32;     // 32 bits per pixel.
    tga[17] = 0;      // No attribute (alpha) bits.
    tga[18] = 30;     // B
    tga[19] = 20;     // G
    tga[20] = 10;     // R
    tga[21] = 0;      // Unused byte must not become transparency.
    TgaDecodeResult decoded = TgaCodec::decodeFromBytes(tga);
    QVERIFY2(decoded.ok, qPrintable(decoded.errorMessage));
    QCOMPARE(decoded.image.pixelColor(0, 0), QColor(10, 20, 30, 255));

    tga[17] = 8;      // Eight attribute bits: the fourth byte is alpha.
    decoded = TgaCodec::decodeFromBytes(tga);
    QVERIFY(decoded.ok);
    QCOMPARE(decoded.image.pixelColor(0, 0).alpha(), 0);
}

void TestImage::testSpriteSheetSlicingAndBuilding() {
    SpriteData sprite = SpriteData::createEmpty(8, 8, SpriteTexFormat::Normal);
    sprite.frames[0].subFrames[0].pixels.assign(64, 15);

    SpriteFrameEntry f2 = sprite.frames[0];
    f2.subFrames[0].pixels.assign(64, 50);
    sprite.frames.push_back(f2);

    const QImage sheet = ImageIO::buildSpriteSheet({0, 1}, sprite, 2, 2, Qt::transparent);
    QCOMPARE(sheet.size(), QSize(18, 8));

    SpriteSheetSliceOptions sliceOpt;
    sliceOpt.rows = 1;
    sliceOpt.columns = 2;
    sliceOpt.cellWidth = 8;
    sliceOpt.cellHeight = 8;
    sliceOpt.spacingX = 2;
    const std::vector<QImage> sliced = ImageIO::sliceSpriteSheet(sheet, sliceOpt);
    QCOMPARE(sliced.size(), size_t(2));
    QCOMPARE(sliced[0].size(), QSize(8, 8));
    QCOMPARE(sliced[1].size(), QSize(8, 8));
}

void TestImage::testMetadataSidecarRoundTrip() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString jsonPath = tmp.filePath(QStringLiteral("test.sprite.json"));

    SpriteData s = SpriteData::createEmpty(16, 24, SpriteTexFormat::AlphaTest, SpriteType::FacingUpright);
    s.beamLength = 99.0f;
    s.frames[0].subFrames[0].originX = -8;
    s.frames[0].subFrames[0].originY = 12;
    s.frames[0].subFrames[0].interval = 0.25f;

    QString err;
    QVERIFY2(ImageIO::writeMetadataSidecar(jsonPath, s, {0}, &err), qPrintable(err));
    const SpriteMetadataSidecar meta = ImageIO::readMetadataSidecar(jsonPath);
    QVERIFY2(meta.ok, qPrintable(meta.errorMessage));
    QCOMPARE(meta.type, SpriteType::FacingUpright);
    QCOMPARE(meta.texFormat, SpriteTexFormat::AlphaTest);
    QCOMPARE(meta.frames.size(), size_t(1));
    QCOMPARE(meta.frames[0].originX, -8);
    QCOMPARE(meta.frames[0].originY, 12);
    QCOMPARE(meta.frames[0].interval, 0.25f);
}

QTEST_MAIN(TestImage)
#include "test_image.moc"
