#pragma once
#include "CoreMinimal.h"

// Session settings (pause menu > Session Settings), kept in each save. A save that never touched one stores nothing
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
    LiftHeight,      // highest conveyor lift in metres, if above the game's own cap
    NodePurity,      // 0: the map's, 1: impure, 2: normal, 3: pure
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
    {TEXT("Hypertweaks.LiftHeight"), 0.f, 0.f, 1000.f},
    {TEXT("Hypertweaks.NodePurity"), 0.f, 0.f, 3.f},
};

extern float CurrentSettings[SettingCount];
DECLARE_LOG_CATEGORY_EXTERN(LogHypertweaks, Log, All);
