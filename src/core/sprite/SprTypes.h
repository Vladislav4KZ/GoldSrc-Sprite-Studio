#pragma once

#include <cstdint>
#include <QString>

namespace gss {

enum class SpriteType : int32_t {
    VpParallelUpright = 0, // SPR_VP_PARALLEL_UPRIGHT
    FacingUpright = 1,     // SPR_FACING_UPRIGHT
    VpParallel = 2,        // SPR_VP_PARALLEL
    Oriented = 3,          // SPR_ORIENTED
    VpParallelOriented = 4 // SPR_VP_PARALLEL_ORIENTED
};

enum class SpriteTexFormat : int32_t {
    Normal = 0,     // SPR_NORMAL
    Additive = 1,   // SPR_ADDITIVE
    IndexAlpha = 2, // SPR_INDEXALPHA
    AlphaTest = 3   // SPR_ALPHTEST
};

enum class SpriteSyncType : int32_t {
    Sync = 0, // ST_SYNC
    Rand = 1  // ST_RAND
};

enum class SpriteFrameType : int32_t {
    Single = 0, // SPR_SINGLE
    Group = 1   // SPR_GROUP
};

struct RgbColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    bool operator==(const RgbColor& other) const = default;
};

inline bool isValidSpriteType(int32_t value) {
    return value >= 0 && value <= 4;
}

inline bool isValidTexFormat(int32_t value) {
    return value >= 0 && value <= 3;
}

inline bool isValidSyncType(int32_t value) {
    return value >= 0 && value <= 1;
}

inline QString spriteTypeIdentifier(SpriteType t) {
    switch (t) {
        case SpriteType::VpParallelUpright: return QStringLiteral("SPR_VP_PARALLEL_UPRIGHT");
        case SpriteType::FacingUpright:     return QStringLiteral("SPR_FACING_UPRIGHT");
        case SpriteType::VpParallel:        return QStringLiteral("SPR_VP_PARALLEL");
        case SpriteType::Oriented:          return QStringLiteral("SPR_ORIENTED");
        case SpriteType::VpParallelOriented:return QStringLiteral("SPR_VP_PARALLEL_ORIENTED");
    }
    return QStringLiteral("SPR_VP_PARALLEL_UPRIGHT");
}

inline QString texFormatIdentifier(SpriteTexFormat f) {
    switch (f) {
        case SpriteTexFormat::Normal:     return QStringLiteral("SPR_NORMAL");
        case SpriteTexFormat::Additive:   return QStringLiteral("SPR_ADDITIVE");
        case SpriteTexFormat::IndexAlpha: return QStringLiteral("SPR_INDEXALPHA");
        case SpriteTexFormat::AlphaTest:  return QStringLiteral("SPR_ALPHTEST");
    }
    return QStringLiteral("SPR_NORMAL");
}

inline QString syncTypeIdentifier(SpriteSyncType s) {
    switch (s) {
        case SpriteSyncType::Sync: return QStringLiteral("ST_SYNC");
        case SpriteSyncType::Rand: return QStringLiteral("ST_RAND");
    }
    return QStringLiteral("ST_SYNC");
}

} // namespace gss
