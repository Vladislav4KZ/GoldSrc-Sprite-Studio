# Half-Life GoldSrc SPR v2 Binary Format

GoldSrc sprites use the `IDSP` format version `2` stored in little-endian byte order.

## Header (40 bytes)
| Offset | Type | Field | Description |
|---|---|---|---|
| 0 | `char[4]` | `ident` | `"IDSP"` |
| 4 | `int32` | `version` | `2` (GoldSrc) |
| 8 | `int32` | `type` | `0=VP_PARALLEL_UPRIGHT`, `1=FACING_UPRIGHT`, `2=VP_PARALLEL`, `3=ORIENTED`, `4=VP_PARALLEL_ORIENTED` |
| 12 | `int32` | `texFormat` | `0=NORMAL`, `1=ADDITIVE`, `2=INDEXALPHA`, `3=ALPHTEST` |
| 16 | `float32` | `boundingRadius` | Bounding sphere radius |
| 20 | `int32` | `maxWidth` | Maximum frame width |
| 24 | `int32` | `maxHeight` | Maximum frame height |
| 28 | `int32` | `numFrames` | Number of frame entries |
| 32 | `float32` | `beamLength` | Beam length metadata |
| 36 | `int32` | `syncType` | `0=ST_SYNC`, `1=ST_RAND` |

## Palette
- `uint16 paletteCount` (typically `256`, valid range `1..256`)
- `paletteCount * 3` bytes (`R, G, B` triplets)

## Frame Entries (`numFrames`)
Each entry starts with `int32 frameType`:
- `0` (`SPR_SINGLE`): `int32 originX`, `int32 originY`, `int32 width`, `int32 height`, `uint8 pixels[width * height]`
- `1` (`SPR_GROUP`): `int32 numSubFrames`, `float32 intervals[numSubFrames]`, followed by `numSubFrames` single-frame payloads.
  Group intervals are cumulative end times measured from the beginning of the group, not individual frame durations. They must be finite and strictly increasing; a frame's duration is the difference between its endpoint and the preceding endpoint (or zero for the first frame).

## Texture Format Transparency Semantics
- **`SPR_NORMAL` (0)**: All 256 indices are opaque RGB colors from the palette.
- **`SPR_ADDITIVE` (1)**: Rendered with additive blending (`src + dst`); black `(0,0,0)` adds nothing.
- **`SPR_INDEXALPHA` (2)**: `palette[255]` supplies the RGB tint color; each pixel's byte index (`0..255`) represents its opacity alpha.
- **`SPR_ALPHTEST` (3)**: Index `255` is treated as transparent (cutout alpha test); indices `0..254` are opaque.
