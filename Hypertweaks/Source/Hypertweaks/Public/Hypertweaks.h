#pragma once
#include "CoreMinimal.h"
#include "Command/ChatCommandInstance.h"
#include "FGRemoteCallObject.h"
#include "FGSaveInterface.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Settings/FGUserSettingCategory.h"
#include "Subsystem/ModSubsystem.h"
#include "UI/FGInteractWidget.h"
#include "Hypertweaks.generated.h"

class AInstancedFoliageActor;

/** One cell of the map's plants: where they are, and the boxes without grass that were there when they were last looked at. */
struct FHypertweaksPlantCell
{
    FBox Area;
    TArray<FBox> Boxes;
};

/** Page of the per-save settings (pause menu > Mod Savegame Settings). */
UCLASS()
class HYPERTWEAKS_API UHypertweaksSettingsCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksSettingsCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "SettingsCategory", "Hypertweaks"); }
};

// The headings on that page. The game wants a class for each.
UCLASS()
class HYPERTWEAKS_API UHypertweaksInventoryCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksInventoryCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "InventoryHeading", "Inventory"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksHealthCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksHealthCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "HealthHeading", "Health"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksProgressCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksProgressCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "ProgressHeading", "Progress"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksBuildingCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksBuildingCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "BuildingHeading", "Building"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksMovementCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksMovementCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "MovementHeading", "Movement and reach"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksTravelCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksTravelCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "TravelHeading", "Hypertubes and hoverpack"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksWorldCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksWorldCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "WorldHeading", "World"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksChainsawCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHypertweaksChainsawCategory() { mDisplayName = NSLOCTEXT("Hypertweaks", "ChainsawHeading", "Chainsaw"); }
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksGameInstanceModule : public UGameInstanceModule
{
    GENERATED_BODY()
  public:
    UHypertweaksGameInstanceModule();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksWorldModule : public UGameWorldModule
{
    GENERATED_BODY()
  public:
    UHypertweaksWorldModule();
};

/** The weathers you can hold. Auto: the game's own changing weather. Kept in saves, so add new ones at the end. */
UENUM()
enum class EHypertweaksWeather : uint8
{
    Auto,
    Clear,
    Overcast,
    Rain,
    Storm,
};

UCLASS()
class HYPERTWEAKS_API UHypertweaksGrassBox : public UObject
{
    GENERATED_BODY()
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
    /** Server: sets the time of day for everyone, 0 to 24. */
    void SetTime(float Hours);
    /** Server: stops the time of day, or starts it again. */
    void LockTime(bool bLock);
    /** Server: "7", "19:30", "lock" or "unlock". False if it's none of those. */
    bool TimeCommand(const FString &Text);
    bool IsTimeLocked() const { return bTimeLocked; }
    /** Server: changes the weather for everyone and holds it, or lets the game change it again. */
    void SetWeather(EHypertweaksWeather NewWeather);
    /** Server: "auto", "clear", "overcast", "rain" or "storm". False if it's none of those. */
    bool WeatherCommand(const FString &Text);
    EHypertweaksWeather HeldWeather() const { return Weather; }

  private:
    friend struct FHypertweaksSelfTest;
    /** Brings the world in line with the current settings. */
    void Apply();
    void ApplySlots();
    void ApplyPurity();
    void ApplySpeeds();
    /** This machine only: keeps grass and plants from showing under what is built. Runs every two seconds while the setting is on. */
    void UpdateGrass();
    void UpdatePlants(bool bBuilt);
    void ClearGrass();
    void OnSetting(FString Id, FVariant Value);
    UFUNCTION()
    void OnSlotsUnlocked(int32 NewTotal);
    UFUNCTION()
    void OnRep_Settings();
    FTimerHandle SettingsTimer;
    FTimerHandle GrassTimer;
    /** One for each box without grass: the engine keeps each box under an object. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UHypertweaksGrassBox>> GrassBoxes;
    /** What was built when the boxes were made. */
    uint64 GrassBuilt = 0;
    TArray<FBox> NoGrassBoxes;
    /** The loaded plants. */
    TMap<TWeakObjectPtr<AInstancedFoliageActor>, FHypertweaksPlantCell> Plants;
    /** The day or night length isn't the game's own. */
    bool bTimeChanged = false;
    /** Plants don't take the game's own time to grow back. */
    bool bRegrowthChanged = false;
    /** This save's settings, in ESetting order. */
    UPROPERTY(ReplicatedUsing = OnRep_Settings)
    TArray<float> Settings;
    /** We have added inventory slots in this save and not all are gone: only then may any be removed. */
    UPROPERTY(SaveGame)
    bool bSlotsAdded = false;
    /** The time of day stands still. The time itself is in the game's own save data. */
    UPROPERTY(SaveGame, Replicated)
    bool bTimeLocked = false;
    UPROPERTY(SaveGame, Replicated)
    EHypertweaksWeather Weather = EHypertweaksWeather::Auto;
    /** What the map gave each node whose purity we changed. */
    TMap<TWeakObjectPtr<class AFGResourceNode>, uint8> MapPurity;
};

/** /time: opens the time window, or takes the new time, "lock" or "unlock" straight away. Runs on the server. */
UCLASS()
class HYPERTWEAKS_API AHypertweaksTimeCommand : public AChatCommandInstance
{
    GENERATED_BODY()
  public:
    AHypertweaksTimeCommand();
    virtual EExecutionStatus ExecuteCommand_Implementation(UCommandSender *Sender, const TArray<FString> &Arguments, const FString &Label) override;

  protected:
    virtual bool Run(AHypertweaksSubsystem *Subsystem, const FString &Text) { return Subsystem->TimeCommand(Text); }
};

/** /weather: opens the same window, or takes the new weather straight away. */
UCLASS()
class HYPERTWEAKS_API AHypertweaksWeatherCommand : public AHypertweaksTimeCommand
{
    GENERATED_BODY()
  public:
    AHypertweaksWeatherCommand();

  protected:
    virtual bool Run(AHypertweaksSubsystem *Subsystem, const FString &Text) override { return Subsystem->WeatherCommand(Text); }
};

/** What the time window and the hypertube key ask of the server. Anyone may, as with the settings: SML lets every player change those. */
UCLASS()
class HYPERTWEAKS_API UHypertweaksRemoteCallObject : public UFGRemoteCallObject
{
    GENERATED_BODY()
  public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    UFUNCTION(Client, Reliable)
    void Client_OpenTime(AHypertweaksSubsystem *Subsystem);
    UFUNCTION(Server, Reliable)
    void Server_SetTime(AHypertweaksSubsystem *Subsystem, float Hours);
    UFUNCTION(Server, Reliable)
    void Server_LockTime(AHypertweaksSubsystem *Subsystem, bool bLock);
    UFUNCTION(Server, Reliable)
    void Server_SetWeather(AHypertweaksSubsystem *Subsystem, EHypertweaksWeather Weather);
    UFUNCTION(Server, Reliable)
    void Server_LeaveTube();

  private:
    UPROPERTY(Replicated)
    bool mForceNetField_UHypertweaksRemoteCallObject = false;
};

/** The time window, in Slate with the look of the other Hyper mods' windows. mInteractObject is the subsystem. */
UCLASS()
class HYPERTWEAKS_API UHypertweaksTimeWindow : public UFGInteractWidget
{
    GENERATED_BODY()
  public:
    UHypertweaksTimeWindow(const FObjectInitializer &ObjectInitializer);
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry &Geometry, float DeltaSeconds) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry &Geometry, const FKeyEvent &Key) override;
    virtual void OnEscapePressed_Implementation() override { Close(); }
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  private:
    AHypertweaksSubsystem *Subsystem() const { return Cast<AHypertweaksSubsystem>(mInteractObject); }
    UHypertweaksRemoteCallObject *Remote() const;
    /** The game's time, or the one just picked until the server's answer has had time to arrive. */
    float Hours() const;
    void Pick(float NewHours);
    FReply Close();
    TSharedPtr<class SBox> ContentRoot;
    float Picked = 0.f;
    double PickedAt = -1.;
    double SentAt = -1.;
    bool bUnsent = false;
    bool bClosing = false;
};
