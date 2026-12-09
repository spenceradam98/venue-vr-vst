// The parameter table: the single source of truth for the engine, the light show, the plugin's
// AudioProcessorValueTreeState, the presets and the editor's control pages.
#pragma once

#include <array>

namespace vv
{
enum class Kind { Float, Choice, Bool };

// Which page of the editor a control sits on.
enum class Group { Venue, Room, Crowd, Lights, Lasers, Beams, Strobe, Atmos, Camera };

struct ParamDef
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    float centre;          // value shown at 12 o'clock for skewed ranges (0 = linear)
    const char* unit;      // display unit (see formatValue in the processor)
    const char* choices;   // '|' separated, for Choice
    Group group;
};

// X(enumName, id, display name, kind, min, max, default, centre, unit, choices, group)
#define VV_PARAMS(X) \
    /* ---- where you are */ \
    X (Venue,       "venue",        "Venue",             Choice, 0, 9, 0, 0, "", "Basement Club|Warehouse|Superclub|Gig Hall|Arena|Cathedral|Festival Main Stage|Forest Free Party|Railway Arches|Beach Party", Venue) \
    X (View,        "view",         "Viewpoint",         Choice, 0, 7, 1, 0, "", "Front Row|Dancefloor|Back Of The Room|Up High|DJ Booth|Side Of Stage|At The Bar|Outside The Door", Venue) \
    X (Size,        "size",         "Venue Size",        Float, 0.6f, 1.6f, 1, 1, "x", "", Venue) \
    X (Mix,         "mix",          "Mix",               Float, 0, 1, 1, 0, "%", "", Venue) \
    X (LevelMatch,  "level_match",  "Level Match",       Bool, 0, 1, 1, 0, "", "", Venue) \
    X (Safety,      "safety",       "Safety Limiter",    Bool, 0, 1, 1, 0, "", "", Venue) \
    X (OutGain,     "out_gain",     "Output",            Float, -24, 12, 0, 0, "dB", "", Venue) \
    X (Bypass,      "bypass",       "Bypass",            Bool, 0, 1, 0, 0, "", "", Venue) \
    /* ---- the room and the PA */ \
    X (RoomLevel,   "room_amt",     "Room Level",        Float, -18, 12, 0, 0, "dB", "", Room) \
    X (Decay,       "decay",        "Decay",             Float, 0.5f, 2, 1, 1, "x", "", Room) \
    X (Early,       "early",        "Reflections",       Float, -18, 6, 0, 0, "dB", "", Room) \
    X (BassBuild,   "bass_build",   "Bass Build-up",     Float, 0, 2, 1, 0, "x", "", Room) \
    X (Air,         "air",          "Air Absorption",    Float, 0, 2, 1, 0, "x", "", Room) \
    X (PaColour,    "pa_colour",    "PA Colour",         Float, 0, 1, 0.7f, 0, "%", "", Room) \
    X (PaDrive,     "pa_drive",     "PA Drive",          Float, 0, 1, 0.2f, 0, "%", "", Room) \
    X (Sub,         "sub",          "Sub Boost",         Float, -12, 12, 0, 0, "dB", "", Room) \
    X (Width,       "width",        "Stereo Width",      Float, 0, 1.5f, 1, 0, "%", "", Room) \
    X (MonoPa,      "mono_pa",      "Mono PA",           Bool, 0, 1, 0, 0, "", "", Room) \
    /* ---- the crowd (sound and picture) */ \
    X (CrowdLevel,  "crowd_level",  "Crowd Noise",       Float, -60, 0, -26, -24, "dBOff", "", Crowd) \
    X (CrowdSize,   "crowd_size",   "Crowd Size",        Float, 0, 1, 0.7f, 0, "%", "", Crowd) \
    X (CrowdEnergy, "crowd_energy", "Crowd Energy",      Float, 0, 1, 0.7f, 0, "%", "", Crowd) \
    X (CrowdReact,  "crowd_react",  "Cheer On Drops",    Float, 0, 1, 0.6f, 0, "%", "", Crowd) \
    X (Hands,       "crowd_hands",  "Hands Up",          Float, 0, 1, 0.5f, 0, "%", "", Crowd) \
    X (Phones,      "crowd_phones", "Phone Lights",      Float, 0, 1, 0.15f, 0, "%", "", Crowd) \
    /* ---- light show: master */ \
    X (LightsOn,    "lights_on",    "Light Show",        Bool, 0, 1, 1, 0, "", "", Lights) \
    X (Follow,      "lights_follow","Venue House Show",  Bool, 0, 1, 1, 0, "", "", Lights) \
    X (Brightness,  "brightness",   "Brightness",        Float, 0, 1, 0.85f, 0, "%", "", Lights) \
    X (React,       "react",        "Audio React",       Float, 0, 1, 0.7f, 0, "%", "", Lights) \
    X (BeatSync,    "beat_sync",    "Sync To Tempo",     Bool, 0, 1, 1, 0, "", "", Lights) \
    X (Palette,     "palette",      "Colour Palette",    Choice, 0, 9, 0, 0, "", "Rave RGB|Acid Green|Techno Red|Ice Blue|UV Purple|Sunset|Rainbow|Warm White|Gold & Amber|Pink & Teal", Lights) \
    X (ColourSpeed, "colour_speed", "Colour Cycle",      Float, 0, 1, 0.4f, 0, "%", "", Lights) \
    X (Wash,        "wash",         "Wash Lights",       Float, 0, 1, 0.6f, 0, "%", "", Lights) \
    X (WashChase,   "wash_chase",   "Wash Pattern",      Choice, 0, 4, 2, 0, "", "Static|Chase|Pulse|Rainbow Wave|Random", Lights) \
    X (Uv,          "uv",           "UV Blacklight",     Float, 0, 1, 0.2f, 0, "%", "", Lights) \
    X (LedWall,     "led_wall",     "LED Wall",          Choice, 0, 5, 1, 0, "", "Off|Spectrum|Tunnel|Kaleido|Pulse Grid|Waveform", Lights) \
    X (LedLevel,    "led_level",    "LED Wall Level",    Float, 0, 1, 0.7f, 0, "%", "", Lights) \
    X (MirrorBall,  "mirror_ball",  "Mirror Ball",       Float, 0, 1, 0.3f, 0, "%", "", Lights) \
    /* ---- lasers */ \
    X (LaserOn,     "laser_on",     "Lasers",            Bool, 0, 1, 1, 0, "", "", Lasers) \
    X (LaserCount,  "laser_count",  "Laser Count",       Float, 1, 24, 8, 0, "n", "", Lasers) \
    X (LaserPattern,"laser_pattern","Laser Pattern",     Choice, 0, 7, 0, 0, "", "Fan|Tunnel|Liquid Sky|Scanner|Crossfire|Sheet|Starfield|Spiral", Lasers) \
    X (LaserColour, "laser_colour", "Laser Colour",      Choice, 0, 5, 0, 0, "", "Palette|Green|Red|Blue|RGB White|Rainbow", Lasers) \
    X (LaserSpeed,  "laser_speed",  "Laser Speed",       Float, 0, 1, 0.5f, 0, "%", "", Lasers) \
    X (LaserSpread, "laser_spread", "Laser Spread",      Float, 0, 1, 0.6f, 0, "%", "", Lasers) \
    X (LaserLevel,  "laser_level",  "Laser Intensity",   Float, 0, 1, 0.8f, 0, "%", "", Lasers) \
    X (LaserHeight, "laser_height", "Laser Aim Height",  Float, 0, 1, 0.55f, 0, "%", "", Lasers) \
    /* ---- moving heads */ \
    X (BeamOn,      "beam_on",      "Moving Heads",      Bool, 0, 1, 1, 0, "", "", Beams) \
    X (BeamCount,   "beam_count",   "Head Count",        Float, 2, 24, 8, 0, "n", "", Beams) \
    X (BeamMove,    "beam_move",    "Movement",          Choice, 0, 7, 0, 0, "", "Sweep|Circle|Figure 8|Ballyhoo|Fan Out|Crowd Scan|Static Up|Converge", Beams) \
    X (BeamSpeed,   "beam_speed",   "Head Speed",        Float, 0, 1, 0.4f, 0, "%", "", Beams) \
    X (BeamWidth,   "beam_width",   "Beam Width",        Float, 0, 1, 0.3f, 0, "%", "", Beams) \
    X (BeamLevel,   "beam_level",   "Beam Intensity",    Float, 0, 1, 0.8f, 0, "%", "", Beams) \
    X (Gobo,        "gobo",         "Gobo",              Choice, 0, 4, 0, 0, "", "Open|Dots|Star|Breakup|Prism", Beams) \
    /* ---- strobes and drop effects */ \
    X (StrobeOn,    "strobe_on",    "Strobes",           Bool, 0, 1, 1, 0, "", "", Strobe) \
    X (StrobeMode,  "strobe_mode",  "Strobe Mode",       Choice, 0, 4, 0, 0, "", "Beat Sync|Free Run|Drops Only|Build Ramp|Random Sparkle", Strobe) \
    X (StrobeRate,  "strobe_rate",  "Strobe Rate",       Float, 1, 25, 8, 6, "Hz", "", Strobe) \
    X (StrobeDiv,   "strobe_div",   "Strobe Division",   Choice, 0, 4, 2, 0, "", "1/1|1/2|1/4|1/8|1/16", Strobe) \
    X (StrobeLevel, "strobe_level", "Strobe Intensity",  Float, 0, 1, 0.6f, 0, "%", "", Strobe) \
    X (StrobeColour,"strobe_colour","Strobe Colour",     Choice, 0, 3, 0, 0, "", "White|Cold Blue|Palette|UV", Strobe) \
    X (Blinder,     "blinder",      "Blinders On Drops", Float, 0, 1, 0.5f, 0, "%", "", Strobe) \
    X (Pyro,        "pyro",         "Pyro On Drops",     Float, 0, 1, 0, 0, "%", "", Strobe) \
    X (Confetti,    "confetti",     "Confetti On Drops", Float, 0, 1, 0, 0, "%", "", Strobe) \
    /* ---- atmosphere */ \
    X (Haze,        "haze",         "Haze",              Float, 0, 1, 0.5f, 0, "%", "", Atmos) \
    X (DryIce,      "dry_ice",      "Dry Ice",           Float, 0, 1, 0.3f, 0, "%", "", Atmos) \
    X (FogBursts,   "fog_bursts",   "Smoke Machine",     Float, 0, 1, 0.4f, 0, "%", "", Atmos) \
    X (Co2,         "co2",          "CO2 Jets On Drops", Float, 0, 1, 0.3f, 0, "%", "", Atmos) \
    X (FogColour,   "fog_colour",   "Fog Colour",        Choice, 0, 3, 0, 0, "", "Lit By Show|White|Blue Tint|Purple Tint", Atmos) \
    X (FogDrift,    "fog_drift",    "Fog Drift",         Float, 0, 1, 0.4f, 0, "%", "", Atmos) \
    /* ---- camera */ \
    X (Yaw,         "look_yaw",     "Look Around",       Float, -180, 180, 0, 0, "deg", "", Camera) \
    X (Pitch,       "look_pitch",   "Look Up / Down",    Float, -30, 45, 0, 0, "deg", "", Camera) \
    X (Fov,         "fov",          "Field Of View",     Float, 50, 110, 75, 0, "deg", "", Camera) \
    X (HeadBob,     "head_bob",     "Head Bob",          Float, 0, 1, 0.35f, 0, "%", "", Camera) \
    X (Drift,       "cam_drift",    "Camera Drift",      Float, 0, 1, 0, 0, "%", "", Camera) \
    X (Quality,     "quality",      "Visual Quality",    Choice, 0, 2, 1, 0, "", "Low|Medium|High", Camera)

enum P : int
{
#define VV_ENUM(e, ...) e,
    VV_PARAMS (VV_ENUM)
#undef VV_ENUM
    NumParams
};

inline const ParamDef* paramDefs()
{
#define VV_DEF(e, id, name, kind, mn, mx, df, ct, unit, ch, grp) ParamDef { id, name, Kind::kind, (float) (mn), (float) (mx), (float) (df), (float) (ct), unit, ch, Group::grp },
    static const ParamDef defs[NumParams] = { VV_PARAMS (VV_DEF) };
#undef VV_DEF
    return defs;
}

using ParamValues = std::array<float, NumParams>;

// Index for an id string, or -1.
int paramIndex (const char* id);

// Crowd Noise at the bottom of its range switches the crowd off.
constexpr float kCrowdOffDb = -60.0f;

constexpr int kNumVenues = 10;
constexpr int kNumViews = 8;

// The light-show parameters: what the "Venue House Show" swaps when the venue changes.
inline bool isLightParam (int i)
{
    const auto g = paramDefs()[i].group;
    if (i == LightsOn || i == Follow) return false;
    return g == Group::Lights || g == Group::Lasers || g == Group::Beams || g == Group::Strobe || g == Group::Atmos;
}
} // namespace vv
