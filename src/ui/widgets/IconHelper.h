#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

class QWidget;

namespace gss {

class IconHelper {
public:
    static QIcon icon(const QString& name, const QWidget* contextWidget = nullptr);
    static QIcon iconWithColor(const QString& name, const QColor& color);
};

} // namespace gss
