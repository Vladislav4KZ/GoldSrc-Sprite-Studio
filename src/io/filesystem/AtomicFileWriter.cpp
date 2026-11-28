#include "AtomicFileWriter.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

namespace gss {

bool AtomicFileWriter::writeAll(const QString& filePath,
                                const QByteArray& data,
                                QString* errorMessage) {
    const QFileInfo fi(filePath);
    QDir parent = fi.dir();
    if (!parent.exists() && !parent.mkpath(QStringLiteral("."))) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to create destination directory '%1'.").arg(parent.absolutePath());
        }
        return false;
    }

    QSaveFile saveFile(filePath);
    saveFile.setDirectWriteFallback(false);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to open '%1' for writing: %2").arg(filePath, saveFile.errorString());
        }
        return false;
    }

    if (saveFile.write(data) != data.size()) {
        const QString err = saveFile.errorString();
        saveFile.cancelWriting();
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed writing to '%1': %2").arg(filePath, err);
        }
        return false;
    }

    if (!saveFile.commit()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to commit save file '%1': %2").arg(filePath, saveFile.errorString());
        }
        return false;
    }

    return true;
}

} // namespace gss
