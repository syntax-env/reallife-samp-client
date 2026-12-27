#pragma once

#include <cstdint>
#include <cstddef>

class CPed;
struct RpClump;

namespace OutfitProtocol {
    static constexpr uint8_t SLOT_HEAD       = 0;
    static constexpr uint8_t SLOT_HAIR       = 1;
    static constexpr uint8_t SLOT_TOP        = 2;
    static constexpr uint8_t SLOT_UNDERSHIRT = 3;
    static constexpr uint8_t SLOT_LEGS       = 4;
    static constexpr uint8_t SLOT_FEET       = 5;
    static constexpr uint8_t SLOT_GLASSES    = 6;
    static constexpr uint8_t SLOT_MASK       = 7;
    static constexpr uint8_t SLOT_BAG        = 8;
    static constexpr uint8_t SLOT_NECKLACE   = 9;
    static constexpr uint8_t SLOT_COUNT      = 10;

    static constexpr uint8_t TATTOO_TORSO    = 0;
    static constexpr uint8_t TATTOO_HEAD     = 1;
    static constexpr uint8_t TATTOO_LARM     = 2;
    static constexpr uint8_t TATTOO_RARM     = 3;
    static constexpr uint8_t TATTOO_LLEG     = 4;
    static constexpr uint8_t TATTOO_RLEG     = 5;
    static constexpr uint8_t TATTOO_COUNT    = 6;

    static constexpr uint8_t MAKEUP_BLUSH     = 0;
    static constexpr uint8_t MAKEUP_EYESHADOW = 1;
    static constexpr uint8_t MAKEUP_EYEBROWS  = 2;
    static constexpr uint8_t MAKEUP_EYECOLOR  = 3;
    static constexpr uint8_t MAKEUP_LIPSTICK  = 4;
    static constexpr uint8_t MAKEUP_BEARD     = 5;
    static constexpr uint8_t MAKEUP_COUNT     = 6;

    static constexpr uint8_t GENDER_OFF      = 0;
    static constexpr uint8_t GENDER_MALE     = 1;
    static constexpr uint8_t GENDER_FEMALE   = 2;
}

struct OutfitSlotValue {
    uint16_t itemId = 0;
    uint8_t  colorIdx = 0;
};

struct FaceMakeupLayer {
    uint16_t itemId = 0;            // 0 = off, 1..N = of_lay_<type>_<NN>.ofm
    uint32_t colorRGBA = 0xFFFFFFFFu; // 0xRRGGBBAA tint (used for fmt=1 LA layers, optional for RGBA)
    uint8_t  opacity = 255;         // 0..255
};

struct PlayerOutfitState {
    uint8_t genderMode = OutfitProtocol::GENDER_OFF; // 0=off, 1=male, 2=female
    uint8_t skinTone = 0;                            // 0=auto, 1..6=whi/lat/ara/chi/pak/bla
    uint32_t hairColorRGBA = 0xFFFFFFFFu;
    OutfitSlotValue slots[OutfitProtocol::SLOT_COUNT]{};
    uint16_t tattoos[OutfitProtocol::TATTOO_COUNT]{};
    FaceMakeupLayer makeup[OutfitProtocol::MAKEUP_COUNT]{};

    bool IsActive() const {
        return genderMode == OutfitProtocol::GENDER_MALE ||
               genderMode == OutfitProtocol::GENDER_FEMALE;
    }
    bool HasAnyTattoo() const {
        for (uint16_t t : tattoos) if (t != 0) return true;
        return false;
    }
    bool HasAnyMakeup() const {
        for (const auto& m : makeup) if (m.itemId != 0 && m.opacity > 0) return true;
        return false;
    }
};

class COutfitSystem {
public:
    // Ensure outfit_catalog.txt has been loaded from disk. Returns true if available.
    static bool EnsureCatalogLoaded();

    // True if the outfit pack directory + catalog exists on disk.
    static bool IsAvailable();

    // Render all active modular layers of `outfit` onto `ped`'s live RpHAnim skeleton.
    // Returns true if at least one layer rendered cleanly.
    static bool RenderOutfitOnPed(CPed* ped, const PlayerOutfitState& outfit);
    static bool RenderOutfitShadowOnPed(CPed* ped, const PlayerOutfitState& outfit);

    // Clear all cached DFF clumps and TDB textures (call on shutdown / reconnect if needed).
    static void ClearCaches();
};
