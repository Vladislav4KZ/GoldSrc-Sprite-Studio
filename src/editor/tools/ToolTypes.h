#pragma once

namespace gss {

enum class EditorTool {
    Pencil = 0,
    Eraser = 1,
    Eyedropper = 2,
    PaintBucket = 3,
    Line = 4,
    Rectangle = 5,
    FilledRectangle = 6,
    Selection = 7,
    Move = 8,
    Crop = 9
};

enum class CanvasBackgroundMode {
    Checkerboard = 0,
    Dark = 1,
    Light = 2,
    Custom = 3
};

} // namespace gss
