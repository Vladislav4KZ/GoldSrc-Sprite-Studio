# Third-Party Notices

GoldSrc Sprite Studio uses the following frameworks and specifications:

1. **Qt 6 (Core, Gui, Widgets, Svg, Concurrent, Test)**
   - License: LGPLv3 / GPLv3 / Commercial (The Qt Company Ltd.)
   - Used dynamically via system/SDK Qt 6 libraries.

2. **Valve Half-Life GoldSrc SPR v2 Format Reference**
   - Reference: https://github.com/ValveSoftware/halflife (Half-Life SDK `spritegn.h` / sprite engine specifications)
   - Format parser and serializer implemented from scratch in C++20.

3. **Truevision TGA (Targa) Codec**
   - Clean-room C++20 implementation in `src/io/image/TgaCodec.cpp`.
