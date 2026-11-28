#include "IconHelper.h"

#include <QApplication>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QSvgRenderer>
#include <QWidget>

namespace gss {

namespace {

QString svgBodyForName(const QString& name) {
    if (name == QStringLiteral("new")) {
        return QStringLiteral(
            "<path d='M5 2h7l4 4v11a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V3a1 1 0 0 1 1-1z' fill='none' stroke='currentColor' stroke-width='1.7'/>"
            "<path d='M12 2v4h4M10 9v5M7.5 11.5h5' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("open")) {
        return QStringLiteral(
            "<path d='M2.5 5.5A1.5 1.5 0 0 1 4 4h4l2 2h6a1.5 1.5 0 0 1 1.5 1.5v7A1.5 1.5 0 0 1 16 16H4a1.5 1.5 0 0 1-1.5-1.5v-9z' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("save") || name == QStringLiteral("save_as")) {
        return QStringLiteral(
            "<path d='M3 3h11l3 3v11a1 1 0 0 1-1 1H4a1 1 0 0 1-1-1V3z' fill='none' stroke='currentColor' stroke-width='1.7'/>"
            "<rect x='6' y='3' width='6' height='4' fill='none' stroke='currentColor' stroke-width='1.5'/>"
            "<rect x='6' y='11' width='8' height='6' fill='none' stroke='currentColor' stroke-width='1.5'/>");
    }
    if (name == QStringLiteral("import")) {
        return QStringLiteral(
            "<path d='M10 3v9M6.5 8.5L10 12l3.5-3.5' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'/>"
            "<path d='M3 13v3a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-3' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("export")) {
        return QStringLiteral(
            "<path d='M10 12V3M6.5 6.5L10 3l3.5 3.5' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'/>"
            "<path d='M3 13v3a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-3' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("undo")) {
        return QStringLiteral(
            "<path d='M7.2 4L3.5 7.5L7.2 11' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'/>"
            "<path d='M4 7.5H11.5A4.75 4.75 0 0 1 16.25 12.25A4.75 4.75 0 0 1 11.5 17H8' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("redo")) {
        return QStringLiteral(
            "<path d='M12.8 4L16.5 7.5L12.8 11' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'/>"
            "<path d='M16 7.5H8.5A4.75 4.75 0 0 0 3.75 12.25A4.75 4.75 0 0 0 8.5 17H12' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("zoom_in")) {
        return QStringLiteral(
            "<circle cx='8.5' cy='8.5' r='5.5' fill='none' stroke='currentColor' stroke-width='1.7'/>"
            "<path d='M12.5 12.5L17 17M8.5 6v5M6 8.5h5' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("zoom_out")) {
        return QStringLiteral(
            "<circle cx='8.5' cy='8.5' r='5.5' fill='none' stroke='currentColor' stroke-width='1.7'/>"
            "<path d='M12.5 12.5L17 17M6 8.5h5' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("zoom_fit")) {
        return QStringLiteral(
            "<path d='M3 7V3h4M13 3h4v4M17 13v4h-4M7 17H3v-4' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'/>"
            "<rect x='7' y='7' width='6' height='6' fill='none' stroke='currentColor' stroke-width='1.4'/>");
    }
    if (name == QStringLiteral("play")) {
        return QStringLiteral("<polygon points='6,4 16,10 6,16' fill='currentColor'/>");
    }
    if (name == QStringLiteral("pause")) {
        return QStringLiteral("<rect x='5' y='4' width='3.5' height='12' fill='currentColor'/><rect x='11.5' y='4' width='3.5' height='12' fill='currentColor'/>");
    }
    if (name == QStringLiteral("stop")) {
        return QStringLiteral("<rect x='4.5' y='4.5' width='11' height='11' rx='1' fill='currentColor'/>");
    }
    if (name == QStringLiteral("first")) {
        return QStringLiteral("<rect x='4' y='4' width='2' height='12' fill='currentColor'/><polygon points='15,4 7,10 15,16' fill='currentColor'/>");
    }
    if (name == QStringLiteral("prev")) {
        return QStringLiteral("<polygon points='14,4 6,10 14,16' fill='currentColor'/>");
    }
    if (name == QStringLiteral("next")) {
        return QStringLiteral("<polygon points='6,4 14,10 6,16' fill='currentColor'/>");
    }
    if (name == QStringLiteral("last")) {
        return QStringLiteral("<rect x='14' y='4' width='2' height='12' fill='currentColor'/><polygon points='5,4 13,10 5,16' fill='currentColor'/>");
    }
    if (name == QStringLiteral("loop")) {
        return QStringLiteral(
            "<path d='M4 8a5 5 0 0 1 9-3l2 2M15 4v3h-3M16 12a5 5 0 0 1-9 3l-2-2M5 16v-3h3' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("pencil")) {
        return QStringLiteral(
            "<path d='M13.5 3.5l3 3L7 16H4v-3l9.5-9.5z' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("eraser")) {
        return QStringLiteral(
            "<polygon points='10.5,3.5 16.5,9.5 12.5,13.5 6.5,7.5' fill='currentColor' fill-opacity='0.28'/>"
            "<path d='M10.5 3.5L16.5 9.5L9.5 16.5H5L2.5 14V11.5L10.5 3.5Z' fill='none' stroke='currentColor' stroke-width='1.65' stroke-linejoin='round'/>"
            "<line x1='6.5' y1='7.5' x2='12.5' y2='13.5' stroke='currentColor' stroke-width='1.55' stroke-linecap='round'/>"
            "<line x1='5' y1='16.5' x2='17' y2='16.5' stroke='currentColor' stroke-width='1.65' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("eyedropper")) {
        return QStringLiteral(
            "<path d='M13.1 2.8a2.2 2.2 0 0 1 3.1 3.1l-1.8 1.8-3.1-3.1 1.8-1.8z' fill='currentColor'/>"
            "<line x1='10.1' y1='4.1' x2='15.9' y2='9.9' stroke='currentColor' stroke-width='1.9' stroke-linecap='round'/>"
            "<path d='M11.5 6.3l2.2 2.2-6.8 6.8-3.4 1.2 1.2-3.4 6.8-6.8z' fill='none' stroke='currentColor' stroke-width='1.6' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("bucket")) {
        return QStringLiteral(
            "<path d='M7.2 6.8V4.2a2.2 2.2 0 0 1 4.4 0v2.6' fill='none' stroke='currentColor' stroke-width='1.55' stroke-linecap='round'/>"
            "<path d='M4.2 10.6h9.8l-4 4a1.6 1.6 0 0 1-2.2 0l-3.6-4z' fill='currentColor' fill-opacity='0.32'/>"
            "<path d='M3.2 10.4L9 4.6l5.8 5.8-4.4 4.4a1.8 1.8 0 0 1-2.6 0l-4.6-4.4z' fill='none' stroke='currentColor' stroke-width='1.65' stroke-linejoin='round'/>"
            "<line x1='4.0' y1='10.6' x2='14.0' y2='10.6' stroke='currentColor' stroke-width='1.45' stroke-linecap='round'/>"
            "<path d='M16.2 11.6c0 0 2 2.3 2 3.6a2 2 0 0 1-4 0c0-1.3 2-3.6 2-3.6z' fill='currentColor'/>");
    }
    if (name == QStringLiteral("line")) {
        return QStringLiteral(
            "<line x1='4' y1='16' x2='16' y2='4' stroke='currentColor' stroke-width='1.9' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("rect")) {
        return QStringLiteral(
            "<rect x='3.5' y='4.5' width='13' height='11' fill='none' stroke='currentColor' stroke-width='1.7'/>");
    }
    if (name == QStringLiteral("filled_rect")) {
        return QStringLiteral(
            "<rect x='3.5' y='4.5' width='13' height='11' fill='currentColor' stroke='currentColor' stroke-width='1'/>");
    }
    if (name == QStringLiteral("select")) {
        return QStringLiteral(
            "<rect x='3.5' y='3.5' width='13' height='13' fill='none' stroke='currentColor' stroke-width='1.6' stroke-dasharray='3 2'/>");
    }
    if (name == QStringLiteral("move")) {
        return QStringLiteral(
            "<path d='M10 2v16M2 10h16M10 2l-2.5 2.5M10 2l2.5 2.5M10 18l-2.5-2.5M10 18l2.5-2.5M2 10l2.5-2.5M2 10l2.5 2.5M18 10l-2.5-2.5M18 10l-2.5 2.5' fill='none' stroke='currentColor' stroke-width='1.6' stroke-linecap='round' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("crop")) {
        return QStringLiteral(
            "<path d='M6 2v12h12M2 6h12v12' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("add")) {
        return QStringLiteral(
            "<path d='M10 4v12M4 10h12' fill='none' stroke='currentColor' stroke-width='1.9' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("duplicate")) {
        return QStringLiteral(
            "<rect x='3' y='6' width='10' height='11' fill='none' stroke='currentColor' stroke-width='1.6'/>"
            "<path d='M7 6V3h10v11h-4' fill='none' stroke='currentColor' stroke-width='1.6'/>");
    }
    if (name == QStringLiteral("delete")) {
        return QStringLiteral(
            "<path d='M4 6h12M7 6V4h6v2M6 6v10h8V6' fill='none' stroke='currentColor' stroke-width='1.6' stroke-linejoin='round'/>");
    }
    if (name == QStringLiteral("grid")) {
        return QStringLiteral(
            "<rect x='3' y='3' width='14' height='14' fill='none' stroke='currentColor' stroke-width='1.5'/>"
            "<path d='M8 3v14M12 3v14M3 8h14M3 12h14' fill='none' stroke='currentColor' stroke-width='1.2'/>");
    }
    if (name == QStringLiteral("origin")) {
        return QStringLiteral(
            "<circle cx='10' cy='10' r='3.5' fill='none' stroke='currentColor' stroke-width='1.6'/>"
            "<path d='M10 2v4M10 14v4M2 10h4M14 10h4' fill='none' stroke='currentColor' stroke-width='1.6' stroke-linecap='round'/>");
    }
    if (name == QStringLiteral("swap")) {
        return QStringLiteral(
            "<path d='M4 7h11l-3-3M16 13H5l3 3' fill='none' stroke='currentColor' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'/>");
    }
    return QStringLiteral("<circle cx='10' cy='10' r='5' fill='none' stroke='currentColor' stroke-width='1.7'/>");
}

} // namespace

QIcon IconHelper::icon(const QString& name, const QWidget* contextWidget) {
    const QColor fg = contextWidget
        ? contextWidget->palette().color(QPalette::WindowText)
        : (qApp ? qApp->palette().color(QPalette::WindowText) : QColor(220, 224, 230));
    return iconWithColor(name, fg);
}

QIcon IconHelper::iconWithColor(const QString& name, const QColor& color) {
    QString svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 20 20'>%1</svg>")
                      .arg(svgBodyForName(name));
    svg.replace(QStringLiteral("currentColor"), color.name());

    QIcon out;
    const int sizes[] = {16, 20, 24, 32};
    for (int sz : sizes) {
        QPixmap pm(sz, sz);
        pm.fill(Qt::transparent);
        QPainter painter(&pm);
        QSvgRenderer renderer(svg.toUtf8());
        renderer.render(&painter);
        out.addPixmap(pm);
    }
    return out;
}

} // namespace gss
