# GoldSrc Sprite Studio

A native, cross-platform desktop application written in **C++20** and **Qt 6 Widgets** for creating, viewing, editing, animating, and converting Half-Life GoldSrc `.spr` sprite files.

## Features

- **Full GoldSrc SPR v2 Engine (`IDSP`)**: Safe little-endian binary reader and writer supporting `SPR_NORMAL`, `SPR_ADDITIVE`, `SPR_INDEXALPHA`, and `SPR_ALPHTEST`; all five orientation modes; `ST_SYNC` / `ST_RAND`; single and grouped (`SPR_GROUP`) frames with animation intervals; lossless open-save-open preservation.
- **Image Import & Export**: Native support for **PNG**, **BMP**, and **TGA** (uncompressed and RLE-compressed 8/15/16/24/32-bit), sprite sheet slicing and exporting, natural-sorted image sequence import, and JSON metadata sidecars (`*.sprite.json`).
- **Indexed Color Conversion**: Median-Cut 256-color palette generation, custom palette loading (`.pal`, `.gpl`, `.act`, `.bin`), Floyd–Steinberg dithering, alpha threshold and chroma key transparency, and live conversion preview.
- **Pixel-Perfect Editor Workspace**: Zoomable/pannable nearest-neighbor canvas with pixel grid, image bounds, frame origin crosshair, pencil, eraser, eyedropper, paint bucket, line, rectangle, filled rectangle, selection, move, crop, flip/rotate/resize/scale, and full undo/redo history.
- **Customizable Dockable UI**: Detachable, tabifiable, resizable `QDockWidget` panels (Tools, Sprite Frames, Properties, Palette, Animation Timeline) with persistent layouts and `Window → Reset Workspace`.
- **Themes & Localization**: Light, Dark, and live OS System theme modes; built-in English and Russian translations plus hot-loadable UTF-8 JSON translation packs.

## Building

See [docs/BUILDING.md](docs/BUILDING.md) for platform-specific instructions for Windows, Linux, macOS, and FreeBSD.

```bash
cmake --preset default
cmake --build --preset default
ctest --preset default
```
