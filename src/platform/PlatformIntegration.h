#pragma once

#include <QString>

namespace gss {

class PlatformIntegration {
public:
    static QString platformName();
    static bool openDirectoryInFileManager(const QString& path);
    static bool supportsFileAssociationRegistration();
    static bool registerSprFileAssociation(QString* messageOut = nullptr);
};

} // namespace gss
