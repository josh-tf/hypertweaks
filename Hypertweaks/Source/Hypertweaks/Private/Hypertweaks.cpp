#include "Hypertweaks.h"
#include "Settings.h"
#include "Buildables/FGBuildableGeneratorGeoThermal.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "EngineUtils.h"
#include "FGCharacterPlayer.h"
#include "FGHealthComponent.h"
#include "FGInventoryComponent.h"
#include "FGSchematic.h"
#include "FGUnlockSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Hologram/FGConveyorLiftHologram.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceDeposit.h"
#include "Resources/FGResourceNode.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "Settings/FGUserSetting.h"
#include "Settings/FGUserSettingApplyType.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY(LogHypertweaks);
IMPLEMENT_MODULE(FDefaultGameModuleImpl, Hypertweaks)

float CurrentSettings[SettingCount] = {0.f, 1.f, 100.f, 100.f, 100.f, 100.f, 100.f, 0.f, 0.f};

// Friend of the game classes in Config/AccessTransformers.ini.
class FHypertweaksAccess
{
  public:
#if HYPERTWEAKS_SELFTEST
    static float LiftCap(const AFGConveyorLiftHologram *Lift) { return Lift->mMaximumHeight; }
    static void ForgetDamage(AFGCharacterPlayer *Player) { Player->mLastDamageTakenTime = -1000.f; }
    static void JustHurt(AFGCharacterPlayer *Player) { Player->mLastDamageTakenTime = Player->GetWorld()->GetTimeSeconds() - 0.1f; }
    static FString HealingCurve(const AFGCharacterPlayer *Player)
    {
        FString Text = FString::Printf(TEXT(" wait %.1f s;"), Player->mHealthGenerationWaitTime);
        const FRichCurve *Curve = Player->mHealthGenerationRateOverHealthAmount.GetRichCurveConst();
        for (int32 At = 0; At <= 100; At += 5)
            Text += FString::Printf(TEXT(" %d:%.3f"), At, Curve->Eval(At));
        return Text;
    }
#endif
    static void ForgetStackSizes(UFGInventoryComponent *Inventory)
    {
        for (int32 Slot = 0; Slot < Inventory->GetSizeLinear(); ++Slot)
        {
            FInventoryStack &Stack = Inventory->GetStackFromIndex(Slot);
            Stack.Item.CachedStackSize = Stack.CachedMaxStackSize = INDEX_NONE;
        }
    }
    static int32 UnlockedSlots(const AFGCharacterPlayer *Player) { return Player->GetTotalPlayerInventorySlots(); }
    static void Refresh(AFGBuildableResourceExtractor *Miner) { Miner->CalculateProductionCycleTime(); }
    static void Refresh(AFGBuildableGeneratorGeoThermal *Generator)
    {
        if (Generator->GetExtractableResource())
            Generator->OnExtractableResourceSet();
    }
    static void RaiseLift(AFGConveyorLiftHologram *Lift) { Lift->mMaximumHeight = FMath::Max(Lift->mMaximumHeight, CurrentSettings[LiftHeight] * 100.f); }

    // The game's own healing, with the three settings in it.
    static void Heal(AFGCharacterPlayer *Player, float Seconds)
    {
        UFGHealthComponent *Health = Player->GetHealthComponent();
        if (!Player->HasAuthority() || !Health || Health->GetCurrentHealth() <= 0.f || Health->GetCurrentHealth() >= Health->GetMaxHealth() ||
            Player->GetWorld()->GetTimeSeconds() - Player->mLastDamageTakenTime < Player->mHealthGenerationWaitTime * CurrentSettings[RegenWait] / 100.f)
            return;
        const FRichCurve *Curve = Player->mHealthGenerationRateOverHealthAmount.GetRichCurveConst();
        float Lowest = 0.f, Best = 0.f;
        Curve->GetValueRange(Lowest, Best);
        const float Rate = FMath::Lerp(Best, Curve->Eval(Health->GetCurrentHealth()), CurrentSettings[RegenSlowdown] / 100.f) * CurrentSettings[RegenSpeed] / 100.f;
        if (Rate > 0.f)
            Health->Heal(Rate * Seconds, false);
    }

    static void InstallHooks()
    {
        SUBSCRIBE_METHOD(AFGCharacterPlayer::TickHealthGeneration, [](auto &Scope, AFGCharacterPlayer *Player, float Seconds) {
            if (CurrentSettings[RegenSpeed] == 100.f && CurrentSettings[RegenSlowdown] == 100.f && CurrentSettings[RegenWait] == 100.f)
                return; // the game's own
            Heal(Player, Seconds);
            Scope.Cancel();
        });
        SUBSCRIBE_METHOD(AFGCharacterBase::CalculateFallDamage, [](auto &Scope, const AFGCharacterBase *Character, float Speed) {
            if (CurrentSettings[FallDamage] < 100.f && Character->IsA<AFGCharacterPlayer>())
                Scope.Override(FMath::RoundToInt32(Scope(Character, Speed) * CurrentSettings[FallDamage] / 100.f));
        });
        // Milestones only: the MAM asks the same function how long research takes.
        SUBSCRIBE_METHOD(UFGSchematic::GetTimeToComplete, [](auto &Scope, TSubclassOf<UFGSchematic> Schematic) {
            if (CurrentSettings[HubTime] < 100.f && UFGSchematic::GetType(Schematic) == ESchematicType::EST_Milestone)
                Scope.Override(Scope(Schematic) * CurrentSettings[HubTime] / 100.f);
        });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGConveyorLiftHologram::BeginPlay, GetMutableDefault<AFGConveyorLiftHologram>(), [](AFGConveyorLiftHologram *Lift) { RaiseLift(Lift); });
        // Someone joined, respawned or was loaded with the save.
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGCharacterPlayer::BeginPlay, GetMutableDefault<AFGCharacterPlayer>(), [](AFGCharacterPlayer *Player) {
            if (Player->HasAuthority())
                for (TActorIterator<AHypertweaksSubsystem> It(Player->GetWorld()); It; ++It)
                    It->FitSlots(Player);
        });
    }
};

#if HYPERTWEAKS_SELFTEST
#include "SelfTest.inl"
#endif

namespace
{
float SettingValue(const FVariant &Value, float Default)
{
    switch (Value.GetType())
    {
    case EVariantTypes::Float: return Value.GetValue<float>();
    case EVariantTypes::Double: return float(Value.GetValue<double>());
    case EVariantTypes::Int32: return float(Value.GetValue<int32>());
    case EVariantTypes::Bool: return Value.GetValue<bool>() ? 1.f : 0.f;
    default: return Default;
    }
}

// A setting from the game mode's options, where SML keeps the save's session settings ("?SessionSettings=Id=Value,...").
float SettingFromOptions(const FString &Options, int32 Index)
{
    const FString Prefix = FString(SettingInfo[Index].Key) + TEXT("=");
    TArray<FString> Entries;
    UGameplayStatics::ParseOption(Options, USessionSettingsManager::SessionSettingsOption).ParseIntoArray(Entries, TEXT(","));
    for (const FString &Entry : Entries)
        if (Entry.StartsWith(Prefix))
            return SettingValue(USessionSettingsManager::StringToVariant(Entry.RightChop(Prefix.Len())), SettingInfo[Index].Default);
    return SettingInfo[Index].Default;
}

void Store(int32 Index, float Value) { CurrentSettings[Index] = FMath::Clamp(FMath::RoundToFloat(Value), SettingInfo[Index].Min, SettingInfo[Index].Max); }

// The game keeps each item's stack size on its class, so this costs nothing while playing. Returns how many changed.
int32 ApplyStackSizes()
{
    static TMap<TWeakObjectPtr<UClass>, int32> Original;
    static const FIntProperty *Cached = FindFProperty<FIntProperty>(UFGItemDescriptor::StaticClass(), TEXT("mCachedStackSize"));
    if (!Cached || (CurrentSettings[StackMultiplier] <= 1.f && Original.IsEmpty()))
        return 0;
    TArray<UClass *> Classes;
    GetDerivedClasses(UFGItemDescriptor::StaticClass(), Classes);
    int32 Changed = 0;
    for (UClass *Class : Classes)
    {
        if (Class->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists) || UFGItemDescriptor::GetForm(Class) != EResourceForm::RF_SOLID)
            continue; // fluids: pipes, tanks and machines measure them by volume
        const int32 *Known = Original.Find(Class);
        const int32 Vanilla = Known ? *Known : UFGItemDescriptor::GetStackSize(Class);
        if (Vanilla <= 1)
            continue; // equipment and other one-per-slot items carry their own state
        Original.Add(Class, Vanilla);
        const int32 Size = Vanilla * int32(CurrentSettings[StackMultiplier]);
        if (Cached->GetPropertyValue_InContainer(Class->GetDefaultObject()) == Size)
            continue;
        Cached->SetPropertyValue_InContainer(Class->GetDefaultObject(), Size);
        ++Changed;
    }
    return Changed;
}

USMLSessionSetting *MakeSetting(UObject *Outer, int32 Index, const FText &Name, const FText &Tip)
{
    auto *Setting = NewObject<USMLSessionSetting>(Outer, *FString::Printf(TEXT("Setting%d"), Index));
    Setting->StrId = SettingInfo[Index].Key;
    Setting->WidgetsToCreate = {FSettingsWidgetLocationDescriptor(UHypertweaksSettingsCategory::StaticClass(), UHypertweaksSettingsCategory::StaticClass(),
                                                                  nullptr, float(Index))};
    Setting->ApplyType = UFGUserSettingApplyType::StaticClass();
    Setting->DisplayName = Name;
    Setting->ToolTip = Tip;
    if (Index == NodePurity)
    {
        auto *Selector = NewObject<UFGUserSetting_IntSelector>(Setting);
        const FText Names[] = {NSLOCTEXT("Hypertweaks", "PurityMap", "As on the map"), NSLOCTEXT("Hypertweaks", "PurityImpure", "All impure"),
                               NSLOCTEXT("Hypertweaks", "PurityNormal", "All normal"), NSLOCTEXT("Hypertweaks", "PurityPure", "All pure")};
        Selector->IntegerSelectionValues.Reset(); // a new one comes with the game's graphics quality choices
        for (int32 Value = 0; Value < UE_ARRAY_COUNT(Names); ++Value)
        {
            FIntegerSelection &Choice = Selector->IntegerSelectionValues.AddDefaulted_GetRef();
            Choice.Name = Names[Value];
            Choice.Value = Value;
        }
        Setting->ValueSelector = Selector;
    }
    else
    {
        auto *Slider = NewObject<UFGUserSetting_Slider>(Setting);
        Slider->MinValue = Slider->MinDisplayValue = SettingInfo[Index].Min;
        Slider->MaxValue = Slider->MaxDisplayValue = SettingInfo[Index].Max;
        Slider->MaxFractionalDigits = 0;
        Slider->DefaultSliderValue = SettingInfo[Index].Default;
        Setting->ValueSelector = Slider;
    }
    return Setting;
}
} // namespace

void UHypertweaksGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if (Phase == ELifecyclePhase::INITIALIZATION)
    {
        // Registered by Super below; SML stores them in the save.
        SessionSettings.Add(MakeSetting(this, InventorySlots, NSLOCTEXT("Hypertweaks", "SlotsName", "Extra inventory slots"),
                                        NSLOCTEXT("Hypertweaks", "SlotsTip",
                                                  "Added to the slots you have unlocked, for every player. 0 is off. Lowering it never deletes items: slots up to your "
                                                  "last full one stay. Sort your inventory, then change the setting or load the save again to remove the rest.")));
        SessionSettings.Add(MakeSetting(this, StackMultiplier, NSLOCTEXT("Hypertweaks", "StackName", "Stack size multiplier"),
                                        NSLOCTEXT("Hypertweaks", "StackTip",
                                                  "Multiplies how many of an item fit in one slot, everywhere: inventories, containers, machines and vehicles. 1 is off. "
                                                  "Fluids and one-per-slot items such as equipment don't change. Save and load after changing it, so machines and items "
                                                  "already on belts pick it up.")));
        SessionSettings.Add(MakeSetting(this, FallDamage, NSLOCTEXT("Hypertweaks", "FallName", "Fall damage (%)"),
                                        NSLOCTEXT("Hypertweaks", "FallTip", "Damage players take from falling. 100 is the game's own, 0 is none.")));
        SessionSettings.Add(MakeSetting(this, RegenSpeed, NSLOCTEXT("Hypertweaks", "RegenName", "Health regeneration speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "RegenTip",
                                                  "How fast players heal by themselves. 100 is the game's own speed.")));
        SessionSettings.Add(MakeSetting(this, RegenSlowdown, NSLOCTEXT("Hypertweaks", "SlowdownName", "Healing slowdown (%)"),
                                        NSLOCTEXT("Hypertweaks", "SlowdownTip",
                                                  "The game heals you slower the healthier you are. 100 is the game's own slowdown, 0 heals at the fastest rate all the way to full.")));
        SessionSettings.Add(MakeSetting(this, RegenWait, NSLOCTEXT("Hypertweaks", "WaitName", "Healing wait after damage (%)"),
                                        NSLOCTEXT("Hypertweaks", "WaitTip", "How long healing pauses after you take damage. 100 is the game's own wait, 0 is none.")));
        SessionSettings.Add(MakeSetting(this, HubTime, NSLOCTEXT("Hypertweaks", "HubName", "HUB pod return time (%)"),
                                        NSLOCTEXT("Hypertweaks", "HubTip",
                                                  "How long the HUB's freight pod is away after a milestone. 100 is the game's own time, 0 is straight back. Applies from the next launch.")));
        SessionSettings.Add(MakeSetting(this, LiftHeight, NSLOCTEXT("Hypertweaks", "LiftName", "Highest conveyor lift (m)"),
                                        NSLOCTEXT("Hypertweaks", "LiftTip",
                                                  "How tall a single conveyor lift can be built. Anything below the game's own limit of about 48 m changes nothing. Lifts "
                                                  "already built stay if you lower it.")));
        SessionSettings.Add(MakeSetting(this, NodePurity, NSLOCTEXT("Hypertweaks", "PurityName", "Resource node purity"),
                                        NSLOCTEXT("Hypertweaks", "PurityTip",
                                                  "Gives every resource node, well and geyser the same purity, in saves you have already started too. Nodes whose purity "
                                                  "the game's own node settings changed when the save was created keep it.")));
    }
    Super::DispatchLifecycleEvent(Phase);
    if (Phase != ELifecyclePhase::INITIALIZATION)
        return;
    // Every time a world's game mode starts (the server's; clients get the host's from AHypertweaksSubsystem): this
    // save's settings, before anything in the world begins play. The main menu's world resets them to the defaults.
    FGameModeEvents::GameModeInitializedEvent.AddWeakLambda(this, [](AGameModeBase *GameMode) {
        for (int32 Index = 0; Index < SettingCount; ++Index)
            Store(Index, SettingFromOptions(GameMode->OptionsString, Index));
        ApplyStackSizes();
    });
#if !WITH_EDITOR
    FHypertweaksAccess::InstallHooks();
#endif
}

UHypertweaksWorldModule::UHypertweaksWorldModule()
{
    bRootModule = true;
    ModSubsystems.Add(AHypertweaksSubsystem::StaticClass());
}

AHypertweaksSubsystem::AHypertweaksSubsystem()
{
    ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
    PrimaryActorTick.bCanEverTick = false;
}

void AHypertweaksSubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHypertweaksSubsystem, Settings);
}

void AHypertweaksSubsystem::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority())
        return;
    if (USessionSettingsManager *Manager = GetWorld()->GetSubsystem<USessionSettingsManager>())
        for (const FSettingInfo &Info : SettingInfo)
            Manager->SubscribeToOptionUpdate(Info.Key, FOnOptionUpdated::CreateUObject(this, &AHypertweaksSubsystem::OnSetting));
    if (AFGUnlockSubsystem *Unlocks = AFGUnlockSubsystem::Get(this))
        Unlocks->mOnUnlockedMoreInventorySlots.AddUniqueDynamic(this, &AHypertweaksSubsystem::OnSlotsUnlocked);
    Settings = TArray<float>(CurrentSettings, SettingCount);
    // Next tick: every node, miner and player loaded with the save has begun play by then.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &AHypertweaksSubsystem::Apply));
#if HYPERTWEAKS_SELFTEST
    static FTimerHandle TestTimer;
    GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this] { FHypertweaksSelfTest::Run(this); }), 20.f, false);
#endif
}

void AHypertweaksSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
    MapPurity.Reset();
    Super::EndPlay(Reason);
}

void AHypertweaksSubsystem::OnSetting(FString Id, FVariant Value)
{
    for (int32 Index = 0; Index < SettingCount; ++Index)
        if (Id == SettingInfo[Index].Key)
            Store(Index, SettingValue(Value, CurrentSettings[Index]));
    // A dragged slider reports many values a second: each change restarts the timer, so a burst applies once.
    GetWorldTimerManager().SetTimer(SettingsTimer, FTimerDelegate::CreateWeakLambda(this, [this] {
        Settings = TArray<float>(CurrentSettings, SettingCount);
        Apply();
    }), 0.25f, false);
}

// Clients: the host's settings.
void AHypertweaksSubsystem::OnRep_Settings()
{
    if (Settings.Num() != SettingCount)
        return;
    for (int32 Index = 0; Index < SettingCount; ++Index)
        Store(Index, Settings[Index]);
    Apply();
}

void AHypertweaksSubsystem::Apply()
{
    const int32 Resized = ApplyStackSizes();
    if (Resized > 0)
        for (TObjectIterator<UFGInventoryComponent> It; It; ++It)
            if (It->GetWorld() == GetWorld())
                FHypertweaksAccess::ForgetStackSizes(*It);
    if (HasAuthority())
        ApplySlots();
    ApplyPurity();
    FString Values;
    for (int32 Index = 0; Index < SettingCount; ++Index)
        Values += FString::Printf(TEXT(" %s=%.0f"), SettingInfo[Index].Key + 12, CurrentSettings[Index]); // after "Hypertweaks."
    UE_LOG(LogHypertweaks, Display, TEXT("Applied:%s (%d stack sizes changed, %d nodes not at the map's purity)"), *Values, Resized, MapPurity.Num());
}

bool AHypertweaksSubsystem::FitSlots(AFGCharacterPlayer *Player)
{
    const int32 Extra = int32(CurrentSettings[InventorySlots]);
    UFGInventoryComponent *Inventory = Player->GetInventory();
    if (!Inventory || (Extra == 0 && !bSlotsAdded))
        return true;
    bSlotsAdded = true;
    const int32 Want = FHypertweaksAccess::UnlockedSlots(Player) + Extra;
    int32 Keep = Inventory->GetSizeLinear();
    while (Keep > Want && Inventory->IsIndexEmpty(Keep - 1))
        --Keep;
    Keep = FMath::Max(Keep, Want);
    if (Keep != Inventory->GetSizeLinear())
        Inventory->Resize(Keep);
    return Keep == Want;
}

void AHypertweaksSubsystem::ApplySlots()
{
    bool bAllFit = true;
    for (TActorIterator<AFGCharacterPlayer> It(GetWorld()); It; ++It)
        bAllFit &= FitSlots(*It);
    if (bAllFit && CurrentSettings[InventorySlots] == 0.f)
        bSlotsAdded = false;
}

void AHypertweaksSubsystem::OnSlotsUnlocked(int32) { ApplySlots(); }

// Sets the purity the map gave each node, which the game neither saves nor replicates, so the save stays vanilla and
// every machine does this for itself.
void AHypertweaksSubsystem::ApplyPurity()
{
    const int32 Setting = int32(CurrentSettings[NodePurity]);
    if (Setting == 0 && MapPurity.IsEmpty())
        return;
    if (Setting == 0)
    {
        for (const auto &[Node, Purity] : MapPurity)
            if (Node.IsValid())
                Node->SetResourcePurity(EResourcePurity(Purity));
        MapPurity.Reset();
    }
    else
        for (TActorIterator<AFGResourceNode> It(GetWorld()); It; ++It)
            if (!It->IsA<AFGResourceDeposit>())
            {
                if (!MapPurity.Contains(*It))
                {
                    const EResourcePurity Before = It->GetResourcePurity();
                    It->SetResourcePurity(EResourcePurity(Setting - 1));
                    if (It->GetResourcePurity() == Before && Before != EResourcePurity(Setting - 1))
                        continue; // the game's own override wins
                    MapPurity.Add(*It, uint8(Before));
                }
                It->SetResourcePurity(EResourcePurity(Setting - 1));
            }
    for (TActorIterator<AFGBuildableResourceExtractor> It(GetWorld()); It; ++It)
        FHypertweaksAccess::Refresh(*It);
    for (TActorIterator<AFGBuildableGeneratorGeoThermal> It(GetWorld()); It; ++It)
        FHypertweaksAccess::Refresh(*It);
}
