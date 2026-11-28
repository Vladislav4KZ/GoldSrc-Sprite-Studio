#pragma once

#include <QByteArray>
#include <QString>

namespace gss {

class AtomicFileWriter {
public:
    static bool writeAll(const QString& filePath,
                         const QByteArray& data,
                         QString* errorMessage = nullptr);
};

} // namespace gss
