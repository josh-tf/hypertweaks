#pragma once
#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Settings/FGUserSettingCategory.h"
#include "Subsystem/ModSubsystem.h"
#include "Hypertweaks.generated.h"

/** Heading of the per-save settings (pause menu > Mod Savegame Settings). */
UCLASS()
class HYPERTWEAKS_API UHypertweaksSettingsCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksSettingsCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "SettingsCategory", "Hypertweaks"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksGameInstanceModule : public UGameInstanceModule
{
    GENERATED_BODY()
  public:
    UHypertweaksGameInstanceModule() { bRootModule = true; }
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksWorldModule : public UGameWorldModule
{
    GENERATED_BODY()
  public:
    UHypertweaksWorldModule();
};

/** Applies this save's settings when it loads and when one changes, and sends them to clients. Never ticks. */
UCLASS()
class HYPERTWEAKS_API AHypertweaksSubsystem : public AModSubsystem, public IFGSaveInterface
{
    GENERATED_BODY()
  public:
    AHypertweaksSubsystem();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual bool ShouldSave_Implementation() const override { return true; }
    /** Server: gives Player the slots it should have. Only ever removes empty ones. True if it has none left over. */
    bool FitSlots(class AFGCharacterPlayer *Player);

  private:
    friend struct FHypertweaksSelfTest;
    /** Brings the world in line with the current settings. */
    void Apply();
    void ApplySlots();
    void ApplyPurity();
    void ApplySpeeds();
    void OnSetting(FString Id, FVariant Value);
    UFUNCTION()
    void OnSlotsUnlocked(int32 NewTotal);
    UFUNCTION()
    void OnRep_Settings();
    FTimerHandle SettingsTimer;
    /** The day or night length isn't the game's own. */
    bool bTimeChanged = false;
    /** This save's settings, in ESetting order. */
    UPROPERTY(ReplicatedUsing = OnRep_Settings)
    TArray<float> Settings;
    /** We have added inventory slots in this save and not all are gone: only then may any be removed. */
    UPROPERTY(SaveGame)
    bool bSlotsAdded = false;
    /** What the map gave each node whose purity we changed. */
    TMap<TWeakObjectPtr<class AFGResourceNode>, uint8> MapPurity;
};
