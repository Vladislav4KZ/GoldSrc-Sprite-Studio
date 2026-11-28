#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <vector>

namespace gss {

struct TranslationPackInfo {
    QString languageId;
    QString displayName;
    int version = 1;
    QString sourcePath;
    bool builtIn = false;
    bool valid = false;
    QString errorMessage;
    QHash<QString, QString> strings;
};

class TranslationManager : public QObject {
    Q_OBJECT
public:
    static TranslationManager& instance();

    void initialize();
    void discoverLanguages();

    QString userTranslationsDirectory() const;
    QStringList searchDirectories() const;

    const std::vector<TranslationPackInfo>& availablePacks() const { return m_packs; }
    const QStringList& loadWarnings() const { return m_loadWarnings; }

    QString currentLanguage() const { return m_currentLanguage; }
    bool setLanguage(const QString& languageId);

    QString translate(const QString& key) const;
    QString translate(const QString& key, const QString& fallback) const;

    // Validates and parses a JSON translation file
    static TranslationPackInfo parsePackFile(const QString& filePath, bool builtIn = false);

    // Exports an English template JSON file for translators
    bool exportTemplate(const QString& destinationPath, QString* errorMessage = nullptr) const;

signals:
    void languageChanged(const QString& languageId);
    void packsReloaded();

private:
    explicit TranslationManager(QObject* parent = nullptr);

    std::vector<TranslationPackInfo> m_packs;
    QHash<QString, QString> m_englishStrings;
    QHash<QString, QString> m_activeStrings;
    QString m_currentLanguage = QStringLiteral("en");
    QStringList m_loadWarnings;
};

inline QString trKey(const QString& key) {
    return TranslationManager::instance().translate(key);
}

} // namespace gss
