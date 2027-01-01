#pragma once
#include "CoreMinimal.h"

// Session settings (pause menu > Mod Savegame Settings), kept in each save. A save that never touched one stores nothing
// and plays as vanilla: every default below means "leave the game alone".
enum ESetting : int32
{
    InventorySlots,  // extra slots on top of what is unlocked
    StackMultiplier, // solid items that stack hold this many times more
    FallDamage,      // % of the game's
    RegenSpeed,      // % of the game's
    RegenSlowdown,   // % of how much the game's healing slows as health fills up
    RegenWait,       // % of the game's wait after taking damage
    HubTime,         // % of the game's hub pod return time
    ResearchTime,    // % of the game's MAM research times
    CraftSpeed,      // % of the game's craft bench and equipment workshop speed
    LiftHeight,      // highest conveyor lift in metres, if above the game's own cap
    NodePurity,      // 0: the map's, 1: impure, 2: normal, 3: pure
    DayLength,       // % of the game's
    NightLength,     // % of the game's
    SplineLength,    // longest belt, pipe and rail in metres, if above the game's own cap
    NoPoles,         // 1: placing a belt builds no poles or mounts with it
    NoPipeSupports,  // 1: nor does placing a pipe or hypertube build supports
    WireLength,      // longest power line in metres, if above the game's own cap
    PowerLinks,      // most power lines on one connection, if above the game's own
    DismantleLimit,  // most things one mass dismantle takes, if above the game's own limit
    MoveSpeed,       // % of the game's walking and sprinting speeds
    JumpHeight,      // % of the game's
    LadderSpeed,     // % of the game's
    ZiplineSpeed,    // % of the game's
    FlySpeed,        // % of the game's flight mode and hoverpack speeds
    SawRadius,       // % of how far around a cut tree the chainsaw also clears
    SawTime,         // % of the game's time to cut a tree
    SawFuel,         // 1: the chainsaw burns other fuels when its own runs out
    Reach,           // % of how far away the game lets you use things
    RadiationDamage, // % of the game's
    Regrowth,        // % of the days the game's plants take to grow back
    RespawnHealth,   // % of full health after dying, if above the game's own
    FineRotation,    // 1: foundations turn a degree at a time while fine rotating
    ZoopLength,      // most buildings in one row of a zoop, if above the game's own
    TwoWayZoop,      // 1: a zoop can go two ways at once
    TubeSpeed,       // % of the game's slowest hypertube speed
    TubeAcceleration, // % of how fast hypertubes speed you up
    TubeGravity,     // % of how much slopes slow you down and speed you up in a hypertube
    TubeFriction,    // % of the game's
    TubeBends,       // % of how much bends slow you down in a hypertube
    TubeExit,        // 1: a key leaves a hypertube anywhere
    HoverRange,      // % of how far from a power connection the hoverpack works
    HoverAcceleration, // % of the game's
    HoverSprint,     // % of the game's hoverpack sprinting speed
    HoverBraking,    // % of the game's hoverpack friction
    NoGrass,         // 1: no grass grows under foundations and buildings
    SettingCount
};

// The headings on the settings page, in order.
enum EHeading : int32
{
    InventoryHeading,
    HealthHeading,
    ProgressHeading,
    BuildingHeading,
    MovementHeading,
    TravelHeading,
    WorldHeading,
    ChainsawHeading,
    HeadingCount
};
struct FSettingInfo
{
    const TCHAR *Key;
    float Default, Min, Max;
    EHeading Heading;
};

constexpr FSettingInfo SettingInfo[SettingCount] = {
    {TEXT("Hypertweaks.InventorySlots"), 0.f, 0.f, 500.f, InventoryHeading},
    {TEXT("Hypertweaks.StackMultiplier"), 1.f, 1.f, 100.f, InventoryHeading},
    {TEXT("Hypertweaks.FallDamage"), 100.f, 0.f, 100.f, HealthHeading},
    {TEXT("Hypertweaks.RegenSpeed"), 100.f, 100.f, 2000.f, HealthHeading},
    {TEXT("Hypertweaks.RegenSlowdown"), 100.f, 0.f, 100.f, HealthHeading},
    {TEXT("Hypertweaks.RegenWait"), 100.f, 0.f, 100.f, HealthHeading},
    {TEXT("Hypertweaks.HubTime"), 100.f, 0.f, 100.f, ProgressHeading},
    {TEXT("Hypertweaks.ResearchTime"), 100.f, 0.f, 100.f, ProgressHeading},
    {TEXT("Hypertweaks.CraftSpeed"), 100.f, 100.f, 2000.f, ProgressHeading},
    {TEXT("Hypertweaks.LiftHeight"), 0.f, 0.f, 1000.f, BuildingHeading},
    {TEXT("Hypertweaks.NodePurity"), 0.f, 0.f, 3.f, WorldHeading},
    {TEXT("Hypertweaks.DayLength"), 100.f, 10.f, 1000.f, WorldHeading},
    {TEXT("Hypertweaks.NightLength"), 100.f, 0.f, 1000.f, WorldHeading},
    {TEXT("Hypertweaks.SplineLength"), 0.f, 0.f, 500.f, BuildingHeading},
    {TEXT("Hypertweaks.NoPoles"), 0.f, 0.f, 1.f, BuildingHeading},
    {TEXT("Hypertweaks.NoPipeSupports"), 0.f, 0.f, 1.f, BuildingHeading},
    {TEXT("Hypertweaks.WireLength"), 0.f, 0.f, 1000.f, BuildingHeading},
    {TEXT("Hypertweaks.PowerLinks"), 0.f, 0.f, 100.f, BuildingHeading},
    {TEXT("Hypertweaks.DismantleLimit"), 0.f, 0.f, 1000.f, BuildingHeading}, // sent to the host in one message, which holds 2048 at most
    {TEXT("Hypertweaks.MoveSpeed"), 100.f, 100.f, 500.f, MovementHeading},
    {TEXT("Hypertweaks.JumpHeight"), 100.f, 100.f, 500.f, MovementHeading},
    {TEXT("Hypertweaks.LadderSpeed"), 100.f, 100.f, 500.f, MovementHeading},
    {TEXT("Hypertweaks.ZiplineSpeed"), 100.f, 100.f, 500.f, MovementHeading},
    {TEXT("Hypertweaks.FlySpeed"), 100.f, 100.f, 500.f, MovementHeading},
    {TEXT("Hypertweaks.SawRadius"), 100.f, 100.f, 1000.f, ChainsawHeading},
    {TEXT("Hypertweaks.SawTime"), 100.f, 0.f, 100.f, ChainsawHeading},
    {TEXT("Hypertweaks.SawFuel"), 0.f, 0.f, 1.f, ChainsawHeading},
    {TEXT("Hypertweaks.Reach"), 100.f, 100.f, 500.f, MovementHeading},
    {TEXT("Hypertweaks.RadiationDamage"), 100.f, 0.f, 100.f, HealthHeading},
    {TEXT("Hypertweaks.Regrowth"), 100.f, 0.f, 100.f, WorldHeading},
    {TEXT("Hypertweaks.RespawnHealth"), 0.f, 0.f, 100.f, HealthHeading},
    {TEXT("Hypertweaks.FineRotation"), 0.f, 0.f, 1.f, BuildingHeading},
    {TEXT("Hypertweaks.ZoopLength"), 0.f, 0.f, 50.f, BuildingHeading}, // two ways that is 2,500 buildings, all made in one frame
    {TEXT("Hypertweaks.TwoWayZoop"), 0.f, 0.f, 1.f, BuildingHeading},
    {TEXT("Hypertweaks.TubeSpeed"), 100.f, 100.f, 2000.f, TravelHeading},
    {TEXT("Hypertweaks.TubeAcceleration"), 100.f, 100.f, 2000.f, TravelHeading},
    {TEXT("Hypertweaks.TubeGravity"), 100.f, 0.f, 200.f, TravelHeading},
    {TEXT("Hypertweaks.TubeFriction"), 100.f, 0.f, 100.f, TravelHeading},
    {TEXT("Hypertweaks.TubeBends"), 100.f, 0.f, 100.f, TravelHeading},
    {TEXT("Hypertweaks.TubeExit"), 0.f, 0.f, 1.f, TravelHeading},
    {TEXT("Hypertweaks.HoverRange"), 100.f, 100.f, 1000.f, TravelHeading},
    {TEXT("Hypertweaks.HoverAcceleration"), 100.f, 100.f, 1000.f, TravelHeading},
    {TEXT("Hypertweaks.HoverSprint"), 100.f, 100.f, 500.f, TravelHeading},
    {TEXT("Hypertweaks.HoverBraking"), 100.f, 100.f, 1000.f, TravelHeading},
    {TEXT("Hypertweaks.NoGrass"), 0.f, 0.f, 1.f, WorldHeading},
};

extern float CurrentSettings[SettingCount];
DECLARE_LOG_CATEGORY_EXTERN(LogHypertweaks, Log, All);
