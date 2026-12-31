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
    SettingCount
};

struct FSettingInfo
{
    const TCHAR *Key;
    float Default, Min, Max;
};

constexpr FSettingInfo SettingInfo[SettingCount] = {
    {TEXT("Hypertweaks.InventorySlots"), 0.f, 0.f, 300.f},
    {TEXT("Hypertweaks.StackMultiplier"), 1.f, 1.f, 100.f},
    {TEXT("Hypertweaks.FallDamage"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.RegenSpeed"), 100.f, 100.f, 2000.f},
    {TEXT("Hypertweaks.RegenSlowdown"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.RegenWait"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.HubTime"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.ResearchTime"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.CraftSpeed"), 100.f, 100.f, 2000.f},
    {TEXT("Hypertweaks.LiftHeight"), 0.f, 0.f, 1000.f},
    {TEXT("Hypertweaks.NodePurity"), 0.f, 0.f, 3.f},
    {TEXT("Hypertweaks.DayLength"), 100.f, 10.f, 1000.f},
    {TEXT("Hypertweaks.NightLength"), 100.f, 0.f, 1000.f},
    {TEXT("Hypertweaks.SplineLength"), 0.f, 0.f, 500.f},
    {TEXT("Hypertweaks.NoPoles"), 0.f, 0.f, 1.f},
    {TEXT("Hypertweaks.NoPipeSupports"), 0.f, 0.f, 1.f},
    {TEXT("Hypertweaks.WireLength"), 0.f, 0.f, 1000.f},
    {TEXT("Hypertweaks.PowerLinks"), 0.f, 0.f, 100.f},
    {TEXT("Hypertweaks.DismantleLimit"), 0.f, 0.f, 1000.f}, // sent to the host in one message, which holds 2048 at most
    {TEXT("Hypertweaks.MoveSpeed"), 100.f, 100.f, 500.f},
    {TEXT("Hypertweaks.JumpHeight"), 100.f, 100.f, 500.f},
    {TEXT("Hypertweaks.LadderSpeed"), 100.f, 100.f, 500.f},
    {TEXT("Hypertweaks.ZiplineSpeed"), 100.f, 100.f, 500.f},
    {TEXT("Hypertweaks.FlySpeed"), 100.f, 100.f, 500.f},
    {TEXT("Hypertweaks.SawRadius"), 100.f, 100.f, 1000.f},
    {TEXT("Hypertweaks.SawTime"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.SawFuel"), 0.f, 0.f, 1.f},
    {TEXT("Hypertweaks.Reach"), 100.f, 100.f, 500.f},
    {TEXT("Hypertweaks.RadiationDamage"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.Regrowth"), 100.f, 0.f, 100.f},
    {TEXT("Hypertweaks.RespawnHealth"), 0.f, 0.f, 100.f},
};

extern float CurrentSettings[SettingCount];
DECLARE_LOG_CATEGORY_EXTERN(LogHypertweaks, Log, All);
