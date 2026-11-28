#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "core/sprite/SpriteData.h"
#include "io/spr/BinaryStream.h"
#include "io/spr/SprReader.h"
#include "io/spr/SprWriter.h"

using namespace gss;

class TestSpr : public QObject {
    Q_OBJECT
private slots:
    void testHeaderAndSingleFrameRoundTrip();
    void testGroupFrameAndIntervalsRoundTrip();
    void testPartialPalettePreservation();
    void testInvalidAndCorruptedFiles();
    void testWriterRejectsInvalidFrameData();
    void testFileSaveAndReloadRoundTrip();
};

void TestSpr::testHeaderAndSingleFrameRoundTrip() {
    SpriteData src;
    src.type = SpriteType::Oriented;
    src.texFormat = SpriteTexFormat::AlphaTest;
    src.syncType = SpriteSyncType::Rand;
    src.boundingRadius = 45.25f;
    src.maxWidth = 16;
    src.maxHeight = 12;
    src.beamLength = 128.5f;
    src.paletteCount = 256;

    for (int i = 0; i < 256; ++i) {
        src.palette[i] = RgbColor{
            static_cast<uint8_t>(i),
            static_cast<uint8_t>(255 - i),
            static_cast<uint8_t>((i * 7) & 0xFF)
        };
    }

    SpriteFrameEntry f0;
    f0.type = SpriteFrameType::Single;
    SpriteSubFrame sub0;
    sub0.originX = -8;
    sub0.originY = 6;
    sub0.width = 16;
    sub0.height = 12;
    sub0.pixels.resize(16 * 12);
    for (size_t i = 0; i < sub0.pixels.size(); ++i) {
        sub0.pixels[i] = static_cast<uint8_t>((i * 13 + 5) & 0xFF);
    }
    f0.subFrames.push_back(sub0);
    src.frames.push_back(f0);

    SprWriteResult wr = SprWriter::serializeToBytes(src);
    QVERIFY2(wr.ok, qPrintable(wr.errorMessage));
    QCOMPARE(wr.bytes.left(4), QByteArray("IDSP"));

    SprReadResult rd = SprReader::readFromBytes(wr.bytes);
    QVERIFY2(rd.ok, qPrintable(rd.errorMessage));
    QVERIFY(rd.warnings.isEmpty());

    QCOMPARE(rd.sprite.type, SpriteType::Oriented);
    QCOMPARE(rd.sprite.texFormat, SpriteTexFormat::AlphaTest);
    QCOMPARE(rd.sprite.syncType, SpriteSyncType::Rand);
    QCOMPARE(rd.sprite.boundingRadius, 45.25f);
    QCOMPARE(rd.sprite.maxWidth, 16);
    QCOMPARE(rd.sprite.maxHeight, 12);
    QCOMPARE(rd.sprite.beamLength, 128.5f);
    QCOMPARE(rd.sprite.paletteCount, uint16_t(256));
    QCOMPARE(rd.sprite.palette, src.palette);
    QCOMPARE(rd.sprite.frames.size(), size_t(1));
    QCOMPARE(rd.sprite.frames[0].subFrames[0].pixels, sub0.pixels);

    // Byte-for-byte re-serialization identity
    SprWriteResult wr2 = SprWriter::serializeToBytes(rd.sprite);
    QVERIFY(wr2.ok);
    QCOMPARE(wr2.bytes, wr.bytes);

    QByteArray withTrailingData = wr.bytes;
    withTrailingData.append("\xDE\xAD", 2);
    SprReadResult trailingRead = SprReader::readFromBytes(withTrailingData);
    QVERIFY2(trailingRead.ok, qPrintable(trailingRead.errorMessage));
    QCOMPARE(trailingRead.sprite.trailingData, QByteArray("\xDE\xAD", 2));
    SprWriteResult trailingWrite = SprWriter::serializeToBytes(trailingRead.sprite);
    QCOMPARE(trailingWrite.bytes, withTrailingData);
}

void TestSpr::testGroupFrameAndIntervalsRoundTrip() {
    SpriteData src = SpriteData::createEmpty(8, 8, SpriteTexFormat::Additive, SpriteType::VpParallel);
    src.frames.clear();

    SpriteFrameEntry group;
    group.type = SpriteFrameType::Group;
    for (int i = 0; i < 3; ++i) {
        SpriteSubFrame sub;
        sub.originX = -4 + i;
        sub.originY = 4 - i;
        sub.width = 8;
        sub.height = 8;
        sub.interval = 0.05f * (i + 1);
        sub.pixels.assign(64, static_cast<uint8_t>(i * 40 + 10));
        group.subFrames.push_back(std::move(sub));
    }
    src.frames.push_back(group);

    SprWriteResult wr = SprWriter::serializeToBytes(src);
    QVERIFY(wr.ok);

    SprReadResult rd = SprReader::readFromBytes(wr.bytes);
    QVERIFY2(rd.ok, qPrintable(rd.errorMessage));
    QCOMPARE(rd.sprite.frames.size(), size_t(1));
    QVERIFY(rd.sprite.frames[0].isGroup());
    QCOMPARE(rd.sprite.frames[0].subFrames.size(), size_t(3));
    QCOMPARE(rd.sprite.totalDisplayFrames(), 3);
    QCOMPARE(rd.sprite.frames[0].subFrames[1].interval, 0.10f);
    QCOMPARE(rd.sprite.frames[0].subFrames[2].originX, -2);
    QCOMPARE(rd.sprite.frames[0].subFrames[2].pixels[0], uint8_t(90));
    QVERIFY(qAbs(rd.sprite.displayFrameDuration(1) - 0.05f) < 0.00001f);
    QVERIFY(qAbs(rd.sprite.displayFrameDuration(2) - 0.05f) < 0.00001f);
}

void TestSpr::testPartialPalettePreservation() {
    SpriteData src = SpriteData::createEmpty(4, 4, SpriteTexFormat::Normal);
    src.paletteCount = 16;
    for (int i = 0; i < 16; ++i) {
        src.palette[i] = RgbColor{static_cast<uint8_t>(i * 15), 10, 20};
    }

    SprWriteResult wr = SprWriter::serializeToBytes(src);
    QVERIFY(wr.ok);
    SprReadResult rd = SprReader::readFromBytes(wr.bytes);
    QVERIFY(rd.ok);
    QCOMPARE(rd.sprite.paletteCount, uint16_t(16));
    for (int i = 0; i < 16; ++i) {
        QCOMPARE(rd.sprite.palette[i], src.palette[i]);
    }
}

void TestSpr::testInvalidAndCorruptedFiles() {
    // 1. Too short
    QVERIFY(!SprReader::readFromBytes(QByteArray("IDSP")).ok);

    // 2. Bad magic
    QByteArray badMagic(64, '\0');
    badMagic[0] = 'X'; badMagic[1] = 'Y'; badMagic[2] = 'Z'; badMagic[3] = 'W';
    QVERIFY(!SprReader::readFromBytes(badMagic).ok);

    // 3. Quake v1 unsupported version
    BinaryWriter v1;
    v1.writeBytes("IDSP", 4);
    v1.writeI32LE(1);
    v1.writeBytes(QByteArray(40, '\0').constData(), 40);
    SprReadResult v1Res = SprReader::readFromBytes(v1.data());
    QVERIFY(!v1Res.ok);
    QVERIFY(v1Res.errorMessage.contains(QStringLiteral("version 1"), Qt::CaseInsensitive));

    // 4. Truncated pixel payload
    SpriteData valid = SpriteData::createEmpty(32, 32);
    SprWriteResult wr = SprWriter::serializeToBytes(valid);
    QVERIFY(wr.ok);
    QByteArray truncated = wr.bytes.left(wr.bytes.size() - 50);
    QVERIFY(!SprReader::readFromBytes(truncated).ok);

    // 5. Out-of-bounds palette count (300)
    BinaryWriter badPal;
    badPal.writeBytes("IDSP", 4);
    badPal.writeI32LE(2);
    badPal.writeI32LE(2);
    badPal.writeI32LE(0);
    badPal.writeF32LE(1.0f);
    badPal.writeI32LE(4);
    badPal.writeI32LE(4);
    badPal.writeI32LE(0);
    badPal.writeF32LE(0.0f);
    badPal.writeI32LE(0);
    badPal.writeU16LE(300);
    QVERIFY(!SprReader::readFromBytes(badPal.data()).ok);

    // A SPR file must contain at least one top-level frame entry.
    QByteArray zeroFrames = wr.bytes;
    zeroFrames[28] = 0;
    zeroFrames[29] = 0;
    zeroFrames[30] = 0;
    zeroFrames[31] = 0;
    QVERIFY(!SprReader::readFromBytes(zeroFrames).ok);
}

void TestSpr::testFileSaveAndReloadRoundTrip() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    const QString path = tmp.filePath(QStringLiteral("roundtrip.spr"));
    SpriteData src = SpriteData::createEmpty(12, 10, SpriteTexFormat::AlphaTest, SpriteType::VpParallelUpright);
    src.frames[0].subFrames[0].pixels[0] = 42;
    src.frames[0].subFrames[0].pixels[119] = 255;

    QString err;
    QVERIFY2(SprWriter::writeToFile(src, path, &err), qPrintable(err));

    SprReadResult rd = SprReader::readFromFile(path);
    QVERIFY2(rd.ok, qPrintable(rd.errorMessage));
    QCOMPARE(rd.sprite, src);
}

void TestSpr::testWriterRejectsInvalidFrameData() {
    SpriteData grouped = SpriteData::createEmpty(4, 4, SpriteTexFormat::Normal);
    grouped.frames.clear();
    SpriteFrameEntry entry;
    entry.type = SpriteFrameType::Group;
    for (int i = 0; i < 2; ++i) {
        SpriteSubFrame sub;
        sub.width = 4;
        sub.height = 4;
        sub.pixels.assign(16, static_cast<uint8_t>(i));
        sub.interval = 0.1f; // Duplicate cumulative endpoint is invalid.
        entry.subFrames.push_back(sub);
    }
    grouped.frames.push_back(entry);
    grouped.recalculateBounds();
    QVERIFY(!SprWriter::serializeToBytes(grouped).ok);

    SpriteData single = SpriteData::createEmpty(4, 4, SpriteTexFormat::Normal);
    const SpriteSubFrame duplicate = single.frames.front().subFrames.front();
    single.frames.front().subFrames.push_back(duplicate);
    QVERIFY(!SprWriter::serializeToBytes(single).ok);

    SpriteData shortIndexAlpha = SpriteData::createEmpty(4, 4, SpriteTexFormat::IndexAlpha);
    shortIndexAlpha.paletteCount = 255;
    QVERIFY(!SprWriter::serializeToBytes(shortIndexAlpha).ok);

    SpriteData validIndexAlpha = SpriteData::createEmpty(4, 4, SpriteTexFormat::IndexAlpha);
    SprWriteResult validIndexAlphaBytes = SprWriter::serializeToBytes(validIndexAlpha);
    QVERIFY(validIndexAlphaBytes.ok);
    QByteArray shortIndexAlphaBytes = validIndexAlphaBytes.bytes;
    shortIndexAlphaBytes[40] = static_cast<char>(255);
    shortIndexAlphaBytes[41] = 0;
    shortIndexAlphaBytes.remove(42 + 255 * 3, 3);
    QVERIFY(!SprReader::readFromBytes(shortIndexAlphaBytes).ok);
}
QTEST_MAIN(TestSpr)
#include "test_spr.moc"
