#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>

namespace gss {

struct TgaDecodeResult {
    bool ok = false;
    QImage image;
    QString errorMessage;
};

class TgaCodec {
public:
    static TgaDecodeResult decodeFromBytes(const QByteArray& bytes);
    static TgaDecodeResult loadFromFile(const QString& filePath);

    static QByteArray encodeToBytes(const QImage& image, bool rleCompress = true);
    static bool saveToFile(const QString& filePath,
                           const QImage& image,
                           bool rleCompress = true,
                           QString* errorMessage = nullptr);
};

} // namespace gss
