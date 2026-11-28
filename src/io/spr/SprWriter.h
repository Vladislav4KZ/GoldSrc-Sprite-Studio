#pragma once

#include "../../core/sprite/SpriteData.h"

#include <QByteArray>
#include <QString>

namespace gss {

struct SprWriteResult {
    bool ok = false;
    QByteArray bytes;
    QString errorMessage;
};

class SprWriter {
public:
    static SprWriteResult serializeToBytes(const SpriteData& sprite);
    static bool writeToFile(const SpriteData& sprite,
                            const QString& filePath,
                            QString* errorMessage = nullptr);
};

} // namespace gss
