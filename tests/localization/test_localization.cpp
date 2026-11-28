#include <QtTest/QtTest>
#include <QFile>
#include <QTemporaryDir>

#include "localization/TranslationManager.h"

using namespace gss;

class TestLocalization : public QObject {
    Q_OBJECT
private slots:
    void testBuiltInEnglishAndRussian();
    void testCustomPackValidationAndFallback();
    void testExportTemplate();
};

void TestLocalization::testBuiltInEnglishAndRussian() {
    auto& tm = TranslationManager::instance();
    tm.initialize();

    QVERIFY(tm.setLanguage(QStringLiteral("en")));
    QCOMPARE(tm.translate(QStringLiteral("menu.file")), QStringLiteral("&File"));

    QVERIFY(tm.setLanguage(QStringLiteral("ru")));
    QCOMPARE(tm.translate(QStringLiteral("menu.file")), QStringLiteral("&Файл"));

    // Fallback to English for missing key
    QCOMPARE(tm.translate(QStringLiteral("nonexistent.key")), QStringLiteral("nonexistent.key"));

    // Switch back to EN
    QVERIFY(tm.setLanguage(QStringLiteral("en")));
}

void TestLocalization::testCustomPackValidationAndFallback() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    const QString validPath = tmp.filePath(QStringLiteral("de.json"));
    {
        QFile f(validPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"language":"de","display_name":"Deutsch","version":1,"translations":{"menu.file":"&Datei"}})");
    }

    const TranslationPackInfo validPack = TranslationManager::parsePackFile(validPath);
    QVERIFY2(validPack.valid, qPrintable(validPack.errorMessage));
    QCOMPARE(validPack.languageId, QStringLiteral("de"));
    QCOMPARE(validPack.strings.value(QStringLiteral("menu.file")), QStringLiteral("&Datei"));

    const QString invalidPath = tmp.filePath(QStringLiteral("bad.json"));
    {
        QFile f(invalidPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"language":"","version":0})");
    }

    const TranslationPackInfo badPack = TranslationManager::parsePackFile(invalidPath);
    QVERIFY(!badPack.valid);
    QVERIFY(!badPack.errorMessage.isEmpty());
}

void TestLocalization::testExportTemplate() {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString tplPath = tmp.filePath(QStringLiteral("template.json"));

    QString err;
    QVERIFY2(TranslationManager::instance().exportTemplate(tplPath, &err), qPrintable(err));
    const TranslationPackInfo parsed = TranslationManager::parsePackFile(tplPath);
    QVERIFY2(parsed.valid, qPrintable(parsed.errorMessage));
    QVERIFY(parsed.strings.contains(QStringLiteral("menu.file")));
    QVERIFY(parsed.strings.contains(QStringLiteral("action.save")));
}

QTEST_MAIN(TestLocalization)
#include "test_localization.moc"
