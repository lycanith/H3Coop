// The rules of chipr.inc without any game call
#pragma once
#include <cstdint>

static const uint32_t kChipUnshared = 0xFFFFFFFFu;  // a chip the level put there that nobody has touched

struct ChipHere {      // the slot in this game
    uint32_t id = 0;   // the shared item in it (0: empty, kChipUnshared: the level's own)
    bool mine = false; // ...and it's this game's to say where it is
};
struct ChipSaid {      // the same slot, as the friend's game last said
    bool known = false;
    uint32_t id = 0;
    bool theirs = false;     // they said it's theirs
    bool ownedHere = false;  // ...but this game owns it (taken a moment ago: they haven't heard)
    bool twin = false;       // they took hold of the level's chip in it (ChipTwin): ours is its double
};
// Whether ours in the slot, the level's own, is the double of one they've had their hand on
static inline bool ChipTwin(bool was, const ChipHere& c, const ChipSaid& s) {
    return c.id == kChipUnshared && (was || (s.known && s.id && s.id != kChipUnshared));
}
enum ChipDo : uint8_t {
    CD_KEEP = 0,
    CD_OUT = 1,    // the friend's chip leaves the slot: they pulled it out
    CD_YIELD = 2,  // our own chip leaves it: the host's is in there
    CD_DROP = 3,   // the level's chip goes: the friend has the shared one, or the host has none (wait a little first)
    CD_SHARE = 4,  // the level's chip is only here: shared, then it's in both (wait a little first)
};
// 108: how far out the friend's chip is shown (0: all the way in)
static inline float ChipGlide(float shown, float said, float dt) {
    float k = dt * 18.f;
    if (k > 1) k = 1;
    float d = said - shown;
    return d < 0.004f && d > -0.004f ? said : shown + d * k;
}
// The chip that belongs in the slot by the friend's word (0: none that's theirs)
static inline uint32_t ChipWanted(const ChipSaid& s) {
    return s.known && s.theirs && !s.ownedHere && s.id && s.id != kChipUnshared ? s.id : 0;
}
// What happens to what's in the slot
static inline ChipDo ChipSlotRule(bool host, const ChipHere& c, const ChipSaid& s) {
    if (c.id == kChipUnshared && s.twin) return CD_DROP;
    if (!s.known || !c.id || c.id == s.id) return CD_KEEP;
    if (c.id == kChipUnshared) return host ? CD_SHARE : CD_DROP;
    if (!c.mine) return s.id == kChipUnshared ? CD_KEEP : CD_OUT;
    return ChipWanted(s) && !host ? CD_YIELD : CD_KEEP;  // ours: they haven't heard yet, or it's in both
}
