#include "Application.h"
#include "SettingsKeys.h"
#include "../localization/TranslationManager.h"
#include "../themes/ThemeManager.h"

#include <QSettings>

namespace gss {

Application::Application(int& argc, char** argv)
    : QApplication(argc, argv) {
    setApplicationName(QStringLiteral("GoldSrcSpriteStudio"));
    setApplicationDisplayName(QStringLiteral("GoldSrc Sprite Studio"));
    setOrganizationName(QStringLiteral("GoldSrcSpriteStudio"));
    setApplicationVersion(QStringLiteral("1.0.0"));
}

void Application::initializeSubsystems() {
    QSettings settings;

    TranslationManager::instance().initialize();
    const QString savedLang = settings.value(keys::kLanguage, QStringLiteral("en")).toString();
    TranslationManager::instance().setLanguage(savedLang);

    const auto themeMode = static_cast<ThemeMode>(settings.value(keys::kThemeMode, static_cast<int>(ThemeMode::System)).toInt());
    ThemeManager::instance().setThemeMode(themeMode);
    ThemeManager::instance().initialize();
}

} // namespace gss
