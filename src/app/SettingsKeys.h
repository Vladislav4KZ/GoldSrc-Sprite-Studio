#pragma once

#include <QString>

namespace gss::keys {

inline const QString kWindowGeometry = QStringLiteral("window/geometry");
inline const QString kWindowState = QStringLiteral("window/state");
inline const QString kThemeMode = QStringLiteral("appearance/themeMode");
inline const QString kLanguage = QStringLiteral("localization/language");
inline const QString kRecentFiles = QStringLiteral("files/recent");
inline const QString kMaxRecentFiles = QStringLiteral("files/maxRecent");
inline const QString kConfirmUnsaved = QStringLiteral("general/confirmUnsaved");

inline const QString kCanvasBgMode = QStringLiteral("canvas/backgroundMode");
inline const QString kCanvasCustomBg = QStringLiteral("canvas/customBackground");
inline const QString kCanvasCheckerSize = QStringLiteral("canvas/checkerboardSize");
inline const QString kCanvasShowGrid = QStringLiteral("canvas/showGrid");
inline const QString kCanvasShowBounds = QStringLiteral("canvas/showBounds");
inline const QString kCanvasShowOrigin = QStringLiteral("canvas/showOrigin");

inline const QString kEditorDefaultBrush = QStringLiteral("editor/defaultBrushSize");
inline const QString kAnimDefaultFps = QStringLiteral("animation/defaultFps");
inline const QString kAnimDefaultLoop = QStringLiteral("animation/defaultLoop");
inline const QString kAnimUseIntervals = QStringLiteral("animation/useFrameIntervals");

} // namespace gss::keys
