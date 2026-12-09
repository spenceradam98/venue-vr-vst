#include "Engine.h"

namespace vv
{
const std::vector<std::string>& presetBanks()
{
    static const std::vector<std::string> b = { "Clubs", "Big Rooms", "Outdoors", "Odd Spots", "Mix Checks" };
    return b;
}

const std::vector<Preset>& factoryPresets()
{
    // clang-format off
    static const std::vector<Preset> p = {
        // ---- Clubs
        { "Sweaty Basement",        "Clubs",     { {"venue", 0}, {"view", 1}, {"crowd_size", 0.9f}, {"crowd_energy", 0.85f} } },
        { "Basement Front Row",     "Clubs",     { {"venue", 0}, {"view", 0}, {"pa_drive", 0.35f} } },
        { "Warehouse Rave",         "Clubs",     { {"venue", 1}, {"view", 1}, {"crowd_energy", 0.9f} } },
        { "Warehouse Mezzanine",    "Clubs",     { {"venue", 1}, {"view", 3} } },
        { "Superclub Peak Time",    "Clubs",     { {"venue", 2}, {"view", 1}, {"crowd_energy", 0.95f}, {"crowd_react", 0.9f} } },
        { "Superclub VIP",          "Clubs",     { {"venue", 2}, {"view", 3}, {"crowd_level", -32} } },
        { "Under The Arches",       "Clubs",     { {"venue", 8}, {"view", 1} } },
        // ---- Big Rooms
        { "Gig Hall Middle",        "Big Rooms", { {"venue", 3}, {"view", 1} } },
        { "Gig Hall Balcony",       "Big Rooms", { {"venue", 3}, {"view", 3} } },
        { "Arena Floor",            "Big Rooms", { {"venue", 4}, {"view", 1}, {"crowd_size", 1} } },
        { "Arena Nosebleeds",       "Big Rooms", { {"venue", 4}, {"view", 3}, {"crowd_phones", 0.6f} } },
        { "Cathedral Rave",         "Big Rooms", { {"venue", 5}, {"view", 1} } },
        { "Cathedral Organ Loft",   "Big Rooms", { {"venue", 5}, {"view", 3}, {"crowd_level", -34} } },
        // ---- Outdoors
        { "Festival Main Stage",    "Outdoors",  { {"venue", 6}, {"view", 1}, {"crowd_size", 1}, {"crowd_react", 0.9f} } },
        { "Festival From The Hill", "Outdoors",  { {"venue", 6}, {"view", 3} } },
        { "Forest Free Party",      "Outdoors",  { {"venue", 7}, {"view", 1} } },
        { "Front Of The Rig",       "Outdoors",  { {"venue", 7}, {"view", 0}, {"pa_drive", 0.45f} } },
        { "Beach At Sunset",        "Outdoors",  { {"venue", 9}, {"view", 1}, {"crowd_energy", 0.5f} } },
        // ---- Odd Spots
        { "DJ Booth Monitors",      "Odd Spots", { {"venue", 2}, {"view", 4} } },
        { "Smoking Area",           "Odd Spots", { {"venue", 0}, {"view", 7}, {"crowd_level", -20} } },
        { "Queue For The Bar",      "Odd Spots", { {"venue", 1}, {"view", 6} } },
        { "Side Of Stage",          "Odd Spots", { {"venue", 4}, {"view", 5} } },
        { "Back In The Woods",      "Odd Spots", { {"venue", 7}, {"view", 7} } },
        { "Campsite At 3am",        "Odd Spots", { {"venue", 6}, {"view", 7}, {"crowd_level", -30} }, 7 },
        // ---- Mix Checks
        { "Mono Club Rig",          "Mix Checks", { {"venue", 0}, {"view", 1}, {"mono_pa", 1}, {"crowd_level", -60} } },
        { "Big Room Low End",       "Mix Checks", { {"venue", 4}, {"view", 2}, {"crowd_level", -60}, {"bass_build", 1.5f} } },
        { "Dry Room Check",         "Mix Checks", { {"venue", 2}, {"view", 0}, {"room_amt", -9}, {"crowd_level", -60} } },
        { "Half Wet Blend",         "Mix Checks", { {"venue", 1}, {"view", 1}, {"mix", 0.5f}, {"crowd_level", -60} } },
    };
    // clang-format on
    return p;
}

ParamValues presetValues (const Preset& preset)
{
    ParamValues v {};
    const auto* defs = paramDefs();
    for (int i = 0; i < NumParams; ++i) v[(size_t) i] = defs[i].def;
    for (const auto& [id, val] : preset.values)
    {
        const int idx = paramIndex (id.c_str());
        if (idx >= 0) v[(size_t) idx] = val;
    }
    const int look = preset.look >= 0 ? preset.look : venue ((int) v[Venue]).houseLook;
    v = lookValues (look, v);
    // overrides win over the look
    for (const auto& [id, val] : preset.values)
    {
        const int idx = paramIndex (id.c_str());
        if (idx >= 0) v[(size_t) idx] = val;
    }
    return v;
}
} // namespace vv
