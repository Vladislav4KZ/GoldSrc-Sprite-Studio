#pragma once

#include "../../core/sprite/SpriteData.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace gss {

struct SprReadResult {
    bool ok = false;
    SpriteData sprite;
    QString errorMessage;
    QStringList warnings;
};

class SprReader {
public:
    static SprReadResult readFromBytes(const QByteArray& bytes);
    static SprReadResult readFromFile(const QString& filePath);
};

} // namespace gss
