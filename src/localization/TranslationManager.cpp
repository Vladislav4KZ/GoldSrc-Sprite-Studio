#include "TranslationManager.h"
#include "../io/filesystem/AtomicFileWriter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <algorithm>

static void initEmbeddedResources() {
    Q_INIT_RESOURCE(resources);
}

namespace gss {

TranslationManager& TranslationManager::instance() {
    static TranslationManager mgr;
    return mgr;
}

TranslationManager::TranslationManager(QObject* parent)
    : QObject(parent) {}

void TranslationManager::initialize() {
    initEmbeddedResources();
    discoverLanguages();
    if (m_activeStrings.isEmpty()) {
        setLanguage(QStringLiteral("en"));
    }
}

QString TranslationManager::userTranslationsDirectory() const {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("translations"));
}

QStringList TranslationManager::searchDirectories() const {
    QStringList dirs;
    dirs << QStringLiteral(":/translations");
    const QString appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        dirs << QDir(appDir).filePath(QStringLiteral("translations"));
    }
    const QString userDir = userTranslationsDirectory();
    if (!userDir.isEmpty()) {
        QDir().mkpath(userDir);
        dirs << userDir;
    }
    return dirs;
}

TranslationPackInfo TranslationManager::parsePackFile(const QString& filePath, bool builtIn) {
    TranslationPackInfo info;
    info.sourcePath = filePath;
    info.builtIn = builtIn;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        info.errorMessage = QStringLiteral("Unable to open translation file '%1': %2")
                                .arg(filePath, file.errorString());
        return info;
    }

    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        info.errorMessage = QStringLiteral("Invalid JSON in '%1': %2")
                                .arg(filePath, parseErr.errorString());
        return info;
    }

    const QJsonObject root = doc.object();
    info.languageId = root.value(QStringLiteral("language")).toString().trimmed();
    info.displayName = root.value(QStringLiteral("display_name")).toString().trimmed();
    info.version = root.value(QStringLiteral("version")).toInt(0);

    if (info.languageId.isEmpty()) {
        info.errorMessage = QStringLiteral("Missing 'language' field in '%1'.").arg(filePath);
        return info;
    }
    if (info.displayName.isEmpty()) {
        info.errorMessage = QStringLiteral("Missing 'display_name' field in '%1'.").arg(filePath);
        return info;
    }
    if (info.version < 1) {
        info.errorMessage = QStringLiteral("Invalid or missing 'version' (>= 1) in '%1'.").arg(filePath);
        return info;
    }
    if (!root.value(QStringLiteral("translations")).isObject()) {
        info.errorMessage = QStringLiteral("Missing 'translations' object in '%1'.").arg(filePath);
        return info;
    }

    const QJsonObject trObj = root.value(QStringLiteral("translations")).toObject();
    for (auto it = trObj.begin(); it != trObj.end(); ++it) {
        if (it.value().isString()) {
            info.strings.insert(it.key(), it.value().toString());
        }
    }

    info.valid = true;
    return info;
}

void TranslationManager::discoverLanguages() {
    m_packs.clear();
    m_englishStrings.clear();
    m_loadWarnings.clear();

    QHash<QString, size_t> idToIndex;

    for (const QString& dirPath : searchDirectories()) {
        QDir dir(dirPath);
        if (!dir.exists()) continue;

        const bool isBuiltIn = dirPath.startsWith(QStringLiteral(":/"));
        const QStringList files = dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        for (const QString& fileName : files) {
            const QString fullPath = dir.filePath(fileName);
            TranslationPackInfo pack = parsePackFile(fullPath, isBuiltIn);
            if (!pack.valid) {
                m_loadWarnings.append(pack.errorMessage);
                continue;
            }
            if (pack.languageId == QStringLiteral("en")) {
                for (auto it = pack.strings.begin(); it != pack.strings.end(); ++it) {
                    m_englishStrings.insert(it.key(), it.value());
                }
            }
            if (idToIndex.contains(pack.languageId)) {
                // External user translation overrides built-in if same language ID
                m_packs[idToIndex[pack.languageId]] = std::move(pack);
            } else {
                idToIndex.insert(pack.languageId, m_packs.size());
                m_packs.push_back(std::move(pack));
            }
        }
    }

    // Re-apply active strings
    setLanguage(m_currentLanguage);
    emit packsReloaded();
}

bool TranslationManager::setLanguage(const QString& languageId) {
    auto it = std::find_if(m_packs.begin(), m_packs.end(), [&](const TranslationPackInfo& p) {
        return p.languageId == languageId && p.valid;
    });
    if (it == m_packs.end()) {
        if (languageId != QStringLiteral("en")) {
            return setLanguage(QStringLiteral("en"));
        }
        return false;
    }

    m_currentLanguage = it->languageId;
    m_activeStrings = it->strings;
    emit languageChanged(m_currentLanguage);
    return true;
}

QString TranslationManager::translate(const QString& key) const {
    auto it = m_activeStrings.constFind(key);
    if (it != m_activeStrings.constEnd() && !it.value().isEmpty()) {
        return it.value();
    }
    auto enIt = m_englishStrings.constFind(key);
    if (enIt != m_englishStrings.constEnd()) {
        return enIt.value();
    }
    return key;
}

QString TranslationManager::translate(const QString& key, const QString& fallback) const {
    auto it = m_activeStrings.constFind(key);
    if (it != m_activeStrings.constEnd() && !it.value().isEmpty()) {
        return it.value();
    }
    auto enIt = m_englishStrings.constFind(key);
    if (enIt != m_englishStrings.constEnd()) {
        return enIt.value();
    }
    return fallback;
}

bool TranslationManager::exportTemplate(const QString& destinationPath, QString* errorMessage) const {
    QJsonObject root;
    root.insert(QStringLiteral("language"), QStringLiteral("xx"));
    root.insert(QStringLiteral("display_name"), QStringLiteral("Your Language Name"));
    root.insert(QStringLiteral("version"), 1);

    QStringList keys = m_englishStrings.keys();
    std::sort(keys.begin(), keys.end());

    QJsonObject trObj;
    for (const QString& k : keys) {
        trObj.insert(k, m_englishStrings.value(k));
    }
    root.insert(QStringLiteral("translations"), trObj);

    const QJsonDocument doc(root);
    return AtomicFileWriter::writeAll(destinationPath, doc.toJson(QJsonDocument::Indented), errorMessage);
}

} // namespace gss
