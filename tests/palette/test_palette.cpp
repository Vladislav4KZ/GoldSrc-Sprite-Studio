#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "core/palette/ColorQuantizer.h"
#include "core/palette/PaletteUtils.h"

using namespace gss;

class TestPalette : public QObject {
    Q_OBJECT
private slots:
    void testMedianCutAndAlphaTestQuantization();
    void testFloydSteinbergDithering();
    void testIndexAlphaQuantization();
    void testPaletteFileFormatsRoundTrip();
    void testPinnedColorsPreservedInQuantization();
};

void TestPalette::testMedianCutAndAlphaTestQuantization() {
    QImage img(16, 16, QImage::Format_RGBA8888);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            if (x == 0 && y == 0) {
                img.setPixelColor(x, y, QColor(0, 0, 0, 0)); // transparent
            } else {
                img.setPixelColor(x, y, QColor(x * 16, y * 16, (x + y) * 8, 255));
            }
        }
    }

    QuantizeOptions opt;
    opt.targetFormat = SpriteTexFormat::AlphaTest;
    opt.dither = DitherMode::None;
    opt.alphaThreshold = 128;

    QuantizedFrameResult res = ColorQuantizer::quantizeImage(img, opt, -8, 8, 0.1f);
    QCOMPARE(res.frame.width, 16);
    QCOMPARE(res.frame.height, 16);
    QCOMPARE(res.frame.pixelAt(0, 0), uint8_t(255));
    QVERIFY(res.frame.pixelAt(8, 8) != uint8_t(255));
}

void TestPalette::testFloydSteinbergDithering() {
    QImage grad(32, 8, QImage::Format_RGBA8888);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 32; ++x) {
            grad.setPixelColor(x, y, QColor(x * 8, x * 8, x * 8, 255));
        }
    }

    // Restrict to 2-color B/W palette so dithering visibly alternates pixels
    std::array<RgbColor, 256> bw{};
    bw[0] = RgbColor{0, 0, 0};
    bw[1] = RgbColor{255, 255, 255};
    for (int i = 2; i < 256; ++i) bw[i] = RgbColor{0, 0, 0};

    QuantizeOptions opt;
    opt.targetFormat = SpriteTexFormat::Normal;
    opt.useCustomPalette = true;
    opt.customPalette = bw;
    opt.dither = DitherMode::FloydSteinberg;

    QuantizedFrameResult dithered = ColorQuantizer::quantizeImage(grad, opt);
    int ones = 0, zeros = 0;
    for (uint8_t px : dithered.frame.pixels) {
        if (px == 1) ++ones;
        else ++zeros;
    }
    QVERIFY(ones > 20);
    QVERIFY(zeros > 20);
}

void TestPalette::testIndexAlphaQuantization() {
    QImage img(4, 4, QImage::Format_RGBA8888);
    img.fill(QColor(255, 128, 0, 200));
    img.setPixelColor(0, 0, QColor(255, 128, 0, 0));

    QuantizeOptions opt;
    opt.targetFormat = SpriteTexFormat::IndexAlpha;
    QuantizedFrameResult res = ColorQuantizer::quantizeImage(img, opt);
    QCOMPARE(res.frame.pixelAt(0, 0), uint8_t(0));
    QCOMPARE(res.frame.pixelAt(1, 1), uint8_t(200));
    QCOMPARE(res.palette[255].r, uint8_t(255));
    QCOMPARE(res.palette[255].g, uint8_t(128));
}

void TestPalette::testPaletteFileFormatsRoundTrip() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    const auto pal = PaletteUtils::createDefaultPalette();
    QString err;

    for (const QString& ext : {QStringLiteral("pal"), QStringLiteral("gpl"), QStringLiteral("act"), QStringLiteral("bin")}) {
        const QString file = tmp.filePath(QStringLiteral("test.") + ext);
        QVERIFY2(PaletteUtils::savePaletteFile(file, pal, &err), qPrintable(err));
        const PaletteLoadResult loaded = PaletteUtils::loadPaletteFile(file);
        QVERIFY2(loaded.ok, qPrintable(loaded.errorMessage));
        QCOMPARE(loaded.colorCount, uint16_t(256));
        QCOMPARE(loaded.palette[0], pal[0]);
        QCOMPARE(loaded.palette[123], pal[123]);
        QCOMPARE(loaded.palette[255], pal[255]);
    }
}

void TestPalette::testPinnedColorsPreservedInQuantization() {
    QImage gradient(64, 64, QImage::Format_RGBA8888);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            gradient.setPixelColor(x, y, QColor((x * 4) % 256, (y * 4) % 256, ((x + y) * 2) % 256, 255));
        }
    }

    const RgbColor pinA{17, 251, 93};
    const RgbColor pinB{249, 13, 199};
    const auto pal = ColorQuantizer::generatePalette({gradient}, 255, 128, {pinA, pinB});

    bool foundA = false;
    bool foundB = false;
    for (int i = 0; i < 255; ++i) {
        if (pal[i] == pinA) foundA = true;
        if (pal[i] == pinB) foundB = true;
    }
    QVERIFY(foundA);
    QVERIFY(foundB);
}

QTEST_MAIN(TestPalette)
#include "test_palette.moc"
