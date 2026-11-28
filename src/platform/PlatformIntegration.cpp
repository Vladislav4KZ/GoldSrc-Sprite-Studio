#include "PlatformIntegration.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace gss {

QString PlatformIntegration::platformName() {
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#elif defined(Q_OS_FREEBSD)
    return QStringLiteral("FreeBSD");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux");
#else
    return QStringLiteral("Unix");
#endif
}

bool PlatformIntegration::openDirectoryInFileManager(const QString& path) {
    QDir().mkpath(path);
    return QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

bool PlatformIntegration::supportsFileAssociationRegistration() {
#if defined(Q_OS_WIN) || defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)
    return true;
#else
    return false;
#endif
}

bool PlatformIntegration::registerSprFileAssociation(QString* messageOut) {
#if defined(Q_OS_WIN)
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    QSettings classes(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"), QSettings::NativeFormat);
    classes.setValue(QStringLiteral(".spr/Default"), QStringLiteral("GoldSrcSpriteStudio.spr"));
    classes.setValue(QStringLiteral("GoldSrcSpriteStudio.spr/Default"), QStringLiteral("Half-Life GoldSrc Sprite"));
    classes.setValue(QStringLiteral("GoldSrcSpriteStudio.spr/DefaultIcon/Default"),
                     QStringLiteral("\"%1\",0").arg(exe));
    classes.setValue(QStringLiteral("GoldSrcSpriteStudio.spr/shell/open/command/Default"),
                     QStringLiteral("\"%1\" \"%2\"").arg(exe, QStringLiteral("%1")));
    classes.sync();
    if (messageOut) {
        *messageOut = QStringLiteral("Registered .spr file association for current Windows user.");
    }
    return true;
#elif defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)
    const QString appsDir = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    if (appsDir.isEmpty()) {
        if (messageOut) *messageOut = QStringLiteral("Could not resolve XDG applications directory.");
        return false;
    }
    QDir().mkpath(appsDir);
    const QString desktopPath = QDir(appsDir).filePath(QStringLiteral("goldsrc-sprite-studio.desktop"));
    QFile f(desktopPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (messageOut) *messageOut = QStringLiteral("Failed to write .desktop entry: %1").arg(f.errorString());
        return false;
    }
    const QString exe = QCoreApplication::applicationFilePath();
    const QByteArray content = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=GoldSrc Sprite Studio\n"
        "Comment=Half-Life GoldSrc Sprite Editor\n"
        "Exec=\"%1\" %%f\n"
        "Terminal=false\n"
        "Categories=Graphics;2DGraphics;\n"
        "MimeType=application/x-goldsrc-spr;\n").arg(exe).toUtf8();
    f.write(content);
    f.close();
    if (messageOut) {
        *messageOut = QStringLiteral("Installed desktop entry at %1").arg(desktopPath);
    }
    return true;
#else
    if (messageOut) {
        *messageOut = QStringLiteral("File associations are managed via the application bundle Info.plist on this platform.");
    }
    return false;
#endif
}

} // namespace gss
