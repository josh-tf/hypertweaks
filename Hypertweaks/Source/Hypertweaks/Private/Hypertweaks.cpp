#include "Hypertweaks.h"
#include "Settings.h"
#include "Buildables/FGBuildableGeneratorGeoThermal.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Engine/AssetManager.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "Equipment/FGBuildGunDismantle.h"
#include "Equipment/FGChainsaw.h"
#include "Equipment/FGHoverPack.h"
#include "FGCharacterMovementComponent.h"
#include "FGCharacterPlayer.h"
#include "FGDismantleModeDescriptor.h"
#include "FGHealthComponent.h"
#include "FGInventoryComponent.h"
#include "FGItemPickup.h"
#include "FGPlayerController.h"
#include "FGPowerConnectionComponent.h"
#include "FGSchematic.h"
#include "FGTimeSubsystem.h"
#include "FGUnlockSubsystem.h"
#include "FGWorkBench.h"
#include "GameFramework/GameModeBase.h"
#include "Hologram/FGConveyorBeltHologram.h"
#include "Hologram/FGConveyorLiftHologram.h"
#include "Hologram/FGFoundationHologram.h"
#include "Hologram/FGPipelineHologram.h"
#include "Hologram/FGRailroadTrackHologram.h"
#include "Hologram/FGRampHologram.h"
#include "Hologram/FGWalkwayHologram.h"
#include "Hologram/FGWallHologram.h"
#include "Hologram/FGWireHologram.h"
#include "Input/FGChildInputMappingContext.h"
#include "InputAction.h"
#include "Internationalization/StringTableRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGItemDescriptorNuclearFuel.h"
#include "Resources/FGResourceDeposit.h"
#include "Resources/FGResourceNode.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "Settings/FGUserSetting.h"
#include "Settings/FGUserSettingApplyType.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#if HYPERTWEAKS_SELFTEST
#include "Components/SplineComponent.h"
#include "FGConstructDisqualifier.h"
#include "FGRadiationSettings.h"
#include "Hologram/FGPoleHologram.h"
#endif

DEFINE_LOG_CATEGORY(LogHypertweaks);

// The key's names in the game's key settings, which scripts/make-assets.py points at.
class FHypertweaksModule : public FDefaultGameModuleImpl
{
  public:
    virtual void StartupModule() override
    {
        LOCTABLE_NEW("Hypertweaks", "Hypertweaks");
        LOCTABLE_SETSTRING("Hypertweaks", "KeyGroup", "Hypertweaks");
        LOCTABLE_SETSTRING("Hypertweaks", "KeyLeaveTube", "Leave the hypertube");
    }
    virtual void ShutdownModule() override { FStringTableRegistry::Get().UnregisterStringTable("Hypertweaks"); }
};
IMPLEMENT_MODULE(FHypertweaksModule, Hypertweaks)

float CurrentSettings[SettingCount] = {0.f, 1.f, 100.f, 100.f, 100.f, 100.f, 100.f, 100.f, 100.f, 0.f, 0.f, 100.f, 100.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 100.f, 100.f, 100.f, 100.f, 100.f, 100.f, 100.f, 0.f, 100.f, 100.f, 100.f, 0.f, 0.f, 0.f, 0.f, 100.f, 100.f, 100.f, 100.f, 100.f, 0.f, 100.f, 100.f, 100.f, 100.f, 0.f};

// The dismantle tool reads its limit from its mode's class when it switches to that mode.
static void ApplyDismantleLimit()
{
    static TMap<TWeakObjectPtr<UClass>, int32> Original;
    static const FIntProperty *Limit = FindFProperty<FIntProperty>(UFGDismantleModeDescriptor::StaticClass(), TEXT("mMultiDismantleLimit"));
    if (!Limit || (CurrentSettings[DismantleLimit] == 0.f && Original.IsEmpty()))
        return;
    TArray<UClass *> Modes;
    GetDerivedClasses(UFGDismantleModeDescriptor::StaticClass(), Modes);
    for (UClass *Mode : Modes)
    {
        UObject *Defaults = Mode->GetDefaultObject();
        const int32 Own = Original.FindOrAdd(Mode, Limit->GetPropertyValue_InContainer(Defaults));
        if (Own > 0) // 0: this mode has no mass dismantle
            Limit->SetPropertyValue_InContainer(Defaults, FMath::Max(Own, int32(CurrentSettings[DismantleLimit])));
    }
}

// Friend of the game classes in Config/AccessTransformers.ini.
class FHypertweaksAccess
{
  public:
#if HYPERTWEAKS_SELFTEST
    static int32 FineStep(const AFGFoundationHologram *Hologram) { return Hologram->mFineTuneRotationStep; }
    // Where a zoop puts its buildings, the first one left out.
    static TArray<FTransform> Zoop(AFGBuildableHologram *Hologram, const FIntVector &Amount)
    {
        Hologram->SetZoopAmount(Amount);
        Hologram->RegenerateZoopInstances();
        return Hologram->GetZoopInstanceTransforms();
    }
    // The same, by aiming at a spot in the foundation's own space from 10 m above it and behind.
    static TArray<FTransform> ZoopTo(AFGFoundationHologram *Hologram, const FVector &Spot)
    {
        const FTransform At = Hologram->GetActorTransform();
        FHitResult Hit;
        Hit.TraceStart = At.TransformPosition(FVector(-500., -500., 1000.));
        Hit.TraceEnd = Hit.TraceStart + (At.TransformPosition(Spot) - Hit.TraceStart) * 1.5;
        Hologram->CreateDefaultFoundationZoop(Hit);
        Hologram->RegenerateZoopInstances();
        return Hologram->GetZoopInstanceTransforms();
    }
    static bool ZoopsSideways(const AFGBuildableHologram *Hologram) { return !(Hologram->mDefaultBlockedZoopDirections & (uint8(EHologramZoopDirections::HZD_Left) | uint8(EHologramZoopDirections::HZD_Right))); }
    static FVector HoverExtras(const AFGHoverPack *Pack) { return FVector(Pack->mHoverSprintMultiplier, Pack->mHoverFriction, Pack->mPowerConnectionSearchRadius); }
    static float LiftCap(const AFGConveyorLiftHologram *Lift) { return Lift->mMaximumHeight; }
    static float Radius(const AFGChainsaw *Saw) { return Saw->mCollateralPickupRadius; }
    static float SprintSpeed(UFGCharacterMovementComponent *Movement)
    {
        TGuardValue<bool> Sprinting(Movement->mIsSprinting, true);
        return Movement->GetMaxSpeed();
    }
    static FString Caps(const AFGConveyorBeltHologram *Belt) { return FString::Printf(TEXT("cap %.0f, is %.0f"), Belt->mMaxSplineLength, Belt->mSplineComponent->GetSplineLength()); }
    static FString Caps(const AFGPipelineHologram *Pipe) { return FString::Printf(TEXT("cap %.0f, is %.0f"), Pipe->mMaxSplineLength, Pipe->mSplineComponent->GetSplineLength()); }
    static FString Caps(const AFGRailroadTrackHologram *Rail) { return FString::Printf(TEXT("cap %.0f, is %.0f"), Rail->mMaxLength, Rail->mSplineComponent->GetSplineLength()); }
    static float Zipline(const UFGCharacterMovementComponent *Movement) { return Movement->mZiplineSpeed; }
    static float FlySprint(const UFGCharacterMovementComponent *Movement) { return Movement->mMaxFlySprintSpeed; }
    static bool BurnsFuel(AFGChainsaw *Saw)
    {
        Saw->mEnergyStored = 0.f;
        return Saw->ConsumeFuel(0.01f);
    }
    static float CutTime(const AFGChainsaw *Saw) { return Saw->mSawDownTreeTime; }
    // Runs the game's own placement check on a straight run of this length.
    template <class T> static bool TooLong(T *Hologram, float Metres, UClass *Reason)
    {
        const FVector Tangent(Metres * 100., 0., 0.);
        Hologram->mSplineData = {FSplinePointData(FVector::ZeroVector, Tangent), FSplinePointData(Tangent, Tangent)};
        Hologram->UpdateSplineComponent();
        Hologram->mBuildStep = ESplineHologramBuildStep(2); // placing the end: rails are only checked then
        Hologram->ResetConstructDisqualifiers();
        Hologram->CheckValidPlacement();
        return HasReason(Hologram, Reason);
    }
    static bool WireTooLong(AFGWireHologram *Wire, UFGCircuitConnectionComponent *From, UFGCircuitConnectionComponent *To)
    {
        Wire->SetConnection(0, From);
        Wire->SetConnection(1, To);
        Wire->ResetConstructDisqualifiers();
        Wire->CheckLength();
        return HasReason(Wire, UFGCDWireTooLong::StaticClass());
    }
    static bool HasReason(const AFGHologram *Hologram, UClass *Reason)
    {
        TArray<TSubclassOf<UFGConstructDisqualifier>> Reasons;
        Hologram->GetConstructDisqualifiers(Reasons);
        return Reasons.Contains(Reason);
    }
    // Builds a 10 m belt or pipe standing on both its poles. Returns what was built beside it, and how many items it cost.
    template <class T> static FIntPoint BuildOnPoles(T *Belt)
    {
        const FVector Tangent(1000., 0., 0.);
        Belt->mSplineData = {FSplinePointData(FVector::ZeroVector, Tangent), FSplinePointData(Tangent, Tangent)};
        Belt->UpdateSplineComponent();
        int32 Poles = 0;
        bool bRight = true, bShown = true;
        for (AFGHologram *Child : Belt->GetHologramChildren())
            if (Child->IsA<AFGPoleHologram>())
            {
                Child->SetDisabled(false); // what the game does when the belt's end is over open ground
                Child->SetActorHiddenInGame(false); // the line above hides it with its owner, here our hidden subsystem
                bShown &= !Child->IsHidden(); // a hidden pole refuses to build
                int32 Seen = 0;
                FString Names;
                TInlineComponentArray<UPrimitiveComponent *> Parts(Child);
                for (const UPrimitiveComponent *Part : Parts)
                    if (Part->IsVisible() && !Part->bHiddenInGame)
                    {
                        ++Seen;
                        Names += FString::Printf(TEXT(" %s (%s on %s)"), *Part->GetName(), *Part->GetClass()->GetName(), *GetNameSafe(Part->GetAttachParent()));
                    }
                UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST %s preview: %d of %d parts seen, actor hidden %d:%s"), *Child->GetName(), Seen, Parts.Num(), Child->IsHidden(), *Names);
                bRight &= (Seen == 0) == LeavesOutSupports(Belt);
                ++Poles;
            }
        int32 Cost = 0;
        for (const FItemAmount &Item : Belt->GetCost(true))
            Cost += Item.Amount;
        TArray<AActor *> Built;
        AActor *Made = Belt->Construct(Built, FNetConstructionID());
        const int32 Beside = Made ? Built.Num() : -1;
        for (AFGHologram *Child : Belt->GetHologramChildren())
            Poles -= Child->IsA<AFGPoleHologram>() && !Child->mIsDisabled;
        for (AActor *Actor : Built)
            if (Actor)
                Actor->Destroy();
        if (Made)
            Made->Destroy();
        if (!bRight || !bShown)
            return FIntPoint(-4, Cost); // the wrong preview
        return FIntPoint(Poles == 0 ? Beside : -2, Cost); // -2: a pole was left switched off
    }
    static FIntPoint GrowDays(const AFGItemPickup *Plant) { return FIntPoint(Plant->mRespawnTimeInDays, Plant->mGrowTimeInDays); }
    static float ReachWithoutCamera(const AFGCharacterPlayer *Player) { return Player->mUseDistance; }
    static float RespawnFactor(const UFGHealthComponent *Health) { return Health->mRespawnHealthFactor; }
    static void DieAndRespawn(AFGCharacterPlayer *Player, AFGPlayerController *Controller)
    {
        Controller->UnPossess();
        Player->GetHealthComponent()->Kill();
        Controller->mRespawningFromDeath = true;
        Controller->Possess(Player);
    }
    // Five seconds of the strongest radiation. Returns the health it took.
    static float Radiate(AFGCharacterPlayer *Player)
    {
        Player->GetHealthComponent()->ResetHealth();
        Player->mRadiationCounter = 0.f;
        const float Before = Player->GetHealthComponent()->GetCurrentHealth();
        for (int32 Tick = 0; Tick < 50; ++Tick)
            Player->ReceiveRadiation_Implementation(1.f, 0.1f, FVector::ForwardVector, GetDefault<UFGRadiationSettings>()->mRadiationDamageType.LoadSynchronous());
        return Before - Player->GetHealthComponent()->GetCurrentHealth();
    }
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
    // The host's: the game sends both lengths to clients.
    static void SetDayAndNight(AFGTimeOfDaySubsystem *Time)
    {
        const auto *Own = Time->GetClass()->GetDefaultObject<AFGTimeOfDaySubsystem>();
        Time->mDayLengthMinutes = Own->mDayLengthMinutes * CurrentSettings[DayLength] / 100.f;
        Time->mNightLengthMinutes = FMath::Max(Own->mNightLengthMinutes * CurrentSettings[NightLength] / 100.f, 0.05f); // the game divides by it
    }

    // Whether this is a belt, pipe or hypertube whose poles, supports and mounts (its child holograms) the settings leave out.
    static bool LeavesOutSupports(const AFGHologram *Hologram)
    {
        return (CurrentSettings[NoPoles] != 0.f && Hologram->IsA<AFGConveyorBeltHologram>()) || (CurrentSettings[NoPipeSupports] != 0.f && Hologram->IsA<AFGPipelineHologram>());
    }
    // Switches them off while the game prices or builds it, so it neither charges for them nor builds them. Only for that
    // long: the belt or pipe rests on them while you place it.
    struct FWithoutSupports
    {
        TArray<AFGHologram *> Poles;
        FWithoutSupports(const AFGHologram *Hologram)
        {
            if (LeavesOutSupports(Hologram))
                for (AFGHologram *Pole : Hologram->GetHologramChildren())
                    if (Pole && !Pole->mIsDisabled)
                    {
                        Pole->mIsDisabled = true;
                        Poles.Add(Pole);
                    }
        }
        ~FWithoutSupports()
        {
            for (AFGHologram *Pole : Poles)
                Pole->mIsDisabled = false;
        }
    };
#if PLATFORM_LINUX
    // SML's hooks return arrays the way only Windows does, and corrupt memory here.
    static inline TArray<FItemAmount> (*OwnCost)(const AFGHologram *, bool) = nullptr;
    static TArray<FItemAmount> Cost(const AFGHologram *Hologram, bool bChildren)
    {
        const FWithoutSupports Without(Hologram);
        return OwnCost(Hologram, bChildren);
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

    static void Raise(float &Cap, ESetting Metres) { Cap = FMath::Max(Cap, CurrentSettings[Metres] * 100.f); }

    // The values the game reads whenever it looks for something to use, and whenever radiation hurts.
    static void SetReachAndRadiation(AFGCharacterPlayer *Player)
    {
        const auto *Own = Player->GetClass()->GetDefaultObject<AFGCharacterPlayer>();
        Player->mUseDistance = Own->mUseDistance * CurrentSettings[Reach] / 100.f;
        Player->mRadiationDamagePerInterval = Own->mRadiationDamagePerInterval * CurrentSettings[RadiationDamage] / 100.f;
    }

    // The game counts whole days, and takes 0 for a plant that never grows back.
    static void SetRegrowth(AFGItemPickup *Plant)
    {
        const auto *Own = Plant->GetClass()->GetDefaultObject<AFGItemPickup>();
        const auto Days = [](int32 OwnDays) { return OwnDays > 0 ? FMath::Max(FMath::RoundToInt32(OwnDays * CurrentSettings[Regrowth] / 100.f), 1) : OwnDays; };
        Plant->mRespawnTimeInDays = Days(Own->mRespawnTimeInDays);
        Plant->mGrowTimeInDays = Days(Own->mGrowTimeInDays);
    }

    // Multiplies what is there, so whatever else changes a player's speeds (equipment, other mods) still counts.
    static void ScaleSpeeds(AFGCharacterPlayer *Player)
    {
        static TMap<TWeakObjectPtr<UFGCharacterMovementComponent>, TMap<ESetting, float>> Scaled;
        auto *Movement = Cast<UFGCharacterMovementComponent>(Player->GetCharacterMovement());
        if (!Movement)
            return;
        for (auto It = Scaled.CreateIterator(); It; ++It)
            if (!It.Key().IsValid())
                It.RemoveCurrent();
        TMap<ESetting, float> &Factors = Scaled.FindOrAdd(Movement);
        auto Scale = [&](ESetting Setting, float Want, std::initializer_list<float *> Speeds) {
            float &Have = Factors.FindOrAdd(Setting, 1.f);
            if (Have == Want)
                return;
            for (float *Speed : Speeds)
                *Speed *= Want / Have;
            Have = Want;
        };
        Scale(MoveSpeed, CurrentSettings[MoveSpeed] / 100.f, {&Movement->MaxWalkSpeed, &Movement->mMaxSprintSpeed});
        Scale(JumpHeight, FMath::Sqrt(CurrentSettings[JumpHeight] / 100.f), {&Movement->JumpZVelocity}); // height goes with the square of the speed
        Scale(LadderSpeed, CurrentSettings[LadderSpeed] / 100.f, {&Movement->mClimbSpeed});
        Scale(ZiplineSpeed, CurrentSettings[ZiplineSpeed] / 100.f, {&Movement->mZiplineSpeed, &Movement->mZiplineSprintSpeed});
        Scale(FlySpeed, CurrentSettings[FlySpeed] / 100.f, {&Movement->MaxFlySpeed, &Movement->mMaxFlySprintSpeed, &Movement->mVerticalFlyingSpeed, &Movement->mVerticalFlyingSprintSpeed});
    }

    static void TuneTubes(AFGCharacterPlayer *Player)
    {
        auto *Movement = Cast<UFGCharacterMovementComponent>(Player->GetCharacterMovement());
        const auto *Template = Movement ? Cast<UFGCharacterMovementComponent>(Movement->GetArchetype()) : nullptr; // the game's own values
        if (!Template)
            return;
        const FPlayerPipeHyperData &Own = Template->mPipeData;
        FPlayerPipeHyperData &Tube = Movement->mPipeData;
        Tube.mMinPipeSpeed = Own.mMinPipeSpeed * CurrentSettings[TubeSpeed] / 100.f;
        Tube.mPipeConstantAcceleration = Own.mPipeConstantAcceleration * CurrentSettings[TubeAcceleration] / 100.f;
        Tube.mPipeGravityStrength = Own.mPipeGravityStrength * CurrentSettings[TubeGravity] / 100.f;
        Tube.mPipeFriction = Own.mPipeFriction * CurrentSettings[TubeFriction] / 100.f;
        Tube.mPipeCurveDamping = Own.mPipeCurveDamping * CurrentSettings[TubeBends] / 100.f;
    }

    // The host's: the game puts the player's own machine right.
    static void LeaveTube(AFGCharacterPlayer *Player)
    {
        auto *Movement = Player ? Cast<UFGCharacterMovementComponent>(Player->GetCharacterMovement()) : nullptr;
        if (CurrentSettings[TubeExit] == 0.f || !Movement || !Movement->IsInHyperPipe())
            return;
        Movement->PipeHyperForceExit(false);
        Player->TeleportTo(Player->GetActorLocation(), Player->GetActorRotation()); // to the nearest free spot: the tube is solid
    }

    static void RaiseZoop(AFGBuildableHologram *Hologram)
    {
        if (Hologram->mMaxZoopAmount > 0) // how many more than the first one; 0 can't be zooped
            Hologram->mMaxZoopAmount = FMath::Max(Hologram->mMaxZoopAmount, int32(CurrentSettings[ZoopLength]) - 1);
    }
    template <class T> static void AllowTwoWays(T *Hologram)
    {
        if (CurrentSettings[TwoWayZoop] != 0.f)
            Hologram->mOnlyAllowLineZoop = false;
    }
    // Foundations always keep only the longer way: go by where the player's aim crosses the foundation's level instead.
    static bool AimFloor(AFGFoundationHologram *Hologram, const FHitResult &Hit)
    {
        if (CurrentSettings[TwoWayZoop] == 0.f || Hologram->mDepth <= 0.f || Hologram->mWidth <= 0.f)
            return false;
        const FTransform &At = Hologram->GetActorTransform();
        const FVector From = At.InverseTransformPositionNoScale(Hit.TraceStart), Aim = At.InverseTransformVectorNoScale(Hit.TraceEnd - Hit.TraceStart);
        if (FMath::IsNearlyZero(Aim.Z, 1.) || From.Z / Aim.Z >= 0.)
            return false; // it never does: the game's own way
        // Clamped first: an aim along the level crosses it far beyond what an integer holds.
        const FVector Cells = ((From - Aim * (From.Z / Aim.Z)) / FVector(Hologram->mDepth, Hologram->mWidth, 1.)).BoundToCube(1000.);
        Hologram->SetZoopAmount(FIntVector(FMath::RoundToInt32(Cells.X), FMath::RoundToInt32(Cells.Y), 0));
        return true;
    }
    // Two ways at once the game fills a whole rectangle of foundations or walls, but only two edges of ramps and walkways,
    // first all of X and then all of Y: add the rest.
    static void FillGrid(AFGBuildableHologram *Hologram, const FIntVector &Zoop)
    {
        const int32 AlongX = FMath::Abs(Zoop.X), AlongY = FMath::Abs(Zoop.Y);
        const TArray<FTransform> Edges = Hologram->GetZoopInstanceTransforms();
        if (CurrentSettings[TwoWayZoop] == 0.f || AlongX == 0 || AlongY == 0 || Edges.Num() != AlongX + AlongY)
            return;
        for (int32 X = 0; X < AlongX; ++X)
            for (int32 Y = AlongX; Y < Edges.Num(); ++Y)
                Hologram->GenerateZoopInstance(FTransform(Edges[X].GetRotation(), Edges[X].GetLocation() + Edges[Y].GetLocation()));
    }

    static void TuneHoverPack(AFGHoverPack *Pack)
    {
        const auto *Own = Pack->GetClass()->GetDefaultObject<AFGHoverPack>();
        Pack->mHoverSpeed = Own->mHoverSpeed * CurrentSettings[FlySpeed] / 100.f;
        Pack->mHoverAccelerationSpeed = Own->mHoverAccelerationSpeed * CurrentSettings[FlySpeed] / 100.f * CurrentSettings[HoverAcceleration] / 100.f;
        Pack->mHoverSprintMultiplier = Own->mHoverSprintMultiplier * CurrentSettings[HoverSprint] / 100.f;
        Pack->mHoverFriction = Own->mHoverFriction * CurrentSettings[HoverBraking] / 100.f;
        Pack->mPowerConnectionSearchRadius = Own->mPowerConnectionSearchRadius * CurrentSettings[HoverRange] / 100.f;
    }

    static void TuneChainsaw(AFGChainsaw *Saw)
    {
        const auto *Own = Saw->GetClass()->GetDefaultObject<AFGChainsaw>();
        Saw->mCollateralPickupRadius = Own->mCollateralPickupRadius * CurrentSettings[SawRadius] / 100.f;
        Saw->mSawDownTreeTime = FMath::Max(Own->mSawDownTreeTime * CurrentSettings[SawTime] / 100.f, 0.05f); // the game divides by it
        Saw->mFuelClass = Own->mFuelClass;
        const auto *Player = Cast<AFGCharacterPlayer>(Saw->GetInstigator());
        const UFGInventoryComponent *Bag = Player ? Player->GetInventory() : nullptr;
        if (CurrentSettings[SawFuel] == 0.f || !Bag || Bag->HasItems(Own->mFuelClass, 1))
            return;
        // The game burns one kind of item, whichever mFuelClass names: the weakest fuel carried, and never nuclear rods.
        float Weakest = MAX_flt;
        for (int32 Slot = 0; Slot < Bag->GetSizeLinear(); ++Slot)
        {
            const TSubclassOf<UFGItemDescriptor> Item = Bag->GetStackFromIndex(Slot).Item.GetItemClass();
            if (!Item || Item->IsChildOf<UFGItemDescriptorNuclearFuel>() || UFGItemDescriptor::GetForm(Item) != EResourceForm::RF_SOLID)
                continue;
            const float Energy = UFGItemDescriptor::GetEnergyValue(Item);
            if (Energy > 0.f && Energy < Weakest)
            {
                Weakest = Energy;
                Saw->mFuelClass = Item;
            }
        }
    }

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
        // The MAM asks the same function how long research takes.
        SUBSCRIBE_METHOD(UFGSchematic::GetTimeToComplete, [](auto &Scope, TSubclassOf<UFGSchematic> Schematic) {
            if (CurrentSettings[HubTime] < 100.f && UFGSchematic::GetType(Schematic) == ESchematicType::EST_Milestone)
                Scope.Override(Scope(Schematic) * CurrentSettings[HubTime] / 100.f);
            else if (CurrentSettings[ResearchTime] < 100.f && (UFGSchematic::GetType(Schematic) == ESchematicType::EST_MAM || UFGSchematic::GetType(Schematic) == ESchematicType::EST_HardDrive))
                Scope.Override(Scope(Schematic) * CurrentSettings[ResearchTime] / 100.f);
        });
        // Called every frame the craft button is held, on the machine of whoever holds it.
        SUBSCRIBE_METHOD(UFGWorkBench::Produce, [](auto &Scope, UFGWorkBench *Bench, float Seconds) {
            if (CurrentSettings[CraftSpeed] > 100.f)
                Scope(Bench, Seconds * CurrentSettings[CraftSpeed] / 100.f);
        });
        SUBSCRIBE_METHOD(UFGCircuitConnectionComponent::GetMaxNumConnections, [](auto &Scope, const UFGCircuitConnectionComponent *Connection) {
            if (CurrentSettings[PowerLinks] > 0.f && !Connection->IsHidden() && Connection->IsA<UFGPowerConnectionComponent>())
                if (const int32 Own = Scope(Connection); Own > 0)
                    Scope.Override(FMath::Max(Own, int32(CurrentSettings[PowerLinks])));
        });
#if PLATFORM_LINUX
        FNativeHookManagerInternal::RegisterHookFunction(TEXT("AFGHologram::GetCost"), ConvertFunctionPointer(&AFGHologram::GetCost), GetMutableDefault<AFGConveyorBeltHologram>(),
                                                         reinterpret_cast<void *>(&Cost), reinterpret_cast<void **>(&OwnCost));
#else
        SUBSCRIBE_METHOD_VIRTUAL(AFGHologram::GetCost, GetMutableDefault<AFGConveyorBeltHologram>(), [](auto &Scope, const AFGHologram *Hologram, bool bChildren) {
            const FWithoutSupports Without(Hologram);
            Scope(Hologram, bChildren);
        });
#endif
        // Nor does it show them while you place it. Only their parts are hidden: the game takes a hidden pole for
        // one aimed at nothing, and refuses to build.
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGHologram::SetActorHiddenInGame, GetMutableDefault<AFGConveyorBeltHologram>(), [](AFGHologram *Hologram, bool) {
            const AFGHologram *Parent = Hologram->GetParentHologram();
            if (!Parent || !LeavesOutSupports(Parent))
                return;
            // One by one: not all hang off the root. Never back: some are always hidden, and each pick of a belt makes new ones.
            TInlineComponentArray<UPrimitiveComponent *> Parts(Hologram);
            for (UPrimitiveComponent *Part : Parts)
                Part->SetHiddenInGame(true);
        });
        SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableHologram::Construct, GetMutableDefault<AFGConveyorBeltHologram>(), [](auto &Scope, AFGBuildableHologram *Hologram, TArray<AActor *> &Children, FNetConstructionID Id) {
            const FWithoutSupports Without(Hologram);
            Scope(Hologram, Children, Id);
        });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGConveyorLiftHologram::BeginPlay, GetMutableDefault<AFGConveyorLiftHologram>(), [](AFGConveyorLiftHologram *Lift) { RaiseLift(Lift); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGConveyorBeltHologram::BeginPlay, GetMutableDefault<AFGConveyorBeltHologram>(), [](AFGConveyorBeltHologram *Belt) { Raise(Belt->mMaxSplineLength, SplineLength); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGPipelineHologram::BeginPlay, GetMutableDefault<AFGPipelineHologram>(), [](AFGPipelineHologram *Pipe) { Raise(Pipe->mMaxSplineLength, SplineLength); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGRailroadTrackHologram::BeginPlay, GetMutableDefault<AFGRailroadTrackHologram>(), [](AFGRailroadTrackHologram *Rail) { Raise(Rail->mMaxLength, SplineLength); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGWireHologram::BeginPlay, GetMutableDefault<AFGWireHologram>(), [](AFGWireHologram *Wire) {
            Raise(Wire->mMaxLength, WireLength);
            Raise(Wire->mMaxPowerTowerLength, WireLength);
        });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBuildableHologram::BeginPlay, GetMutableDefault<AFGBuildableHologram>(), [](AFGBuildableHologram *Hologram) { RaiseZoop(Hologram); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGFoundationHologram::BeginPlay, GetMutableDefault<AFGFoundationHologram>(), [](AFGFoundationHologram *Hologram) {
            AllowTwoWays(Hologram);
            if (CurrentSettings[FineRotation] != 0.f)
                Hologram->mFineTuneRotationStep = 1;
        });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGWallHologram::BeginPlay, GetMutableDefault<AFGWallHologram>(), [](AFGWallHologram *Hologram) { AllowTwoWays(Hologram); });
        SUBSCRIBE_METHOD(AFGFoundationHologram::CreateDefaultFoundationZoop, [](auto &Scope, AFGFoundationHologram *Hologram, const FHitResult &Hit) {
            if (AimFloor(Hologram, Hit))
                Scope.Cancel();
        });
        SUBSCRIBE_METHOD_VIRTUAL(AFGWalkwayHologram::SetZoopFromHitresult, GetMutableDefault<AFGWalkwayHologram>(), [](auto &, AFGWalkwayHologram *Hologram, const FHitResult &) { AllowTwoWays(Hologram); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGRampHologram::CreateZoopInstances, GetMutableDefault<AFGRampHologram>(), [](AFGRampHologram *Hologram, const FIntVector &Zoop) { FillGrid(Hologram, Zoop); });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGWalkwayHologram::CreateZoopInstances, GetMutableDefault<AFGWalkwayHologram>(), [](AFGWalkwayHologram *Hologram, const FIntVector &Zoop) { FillGrid(Hologram, Zoop); });
        SUBSCRIBE_METHOD_VIRTUAL(UFGBuildGunStateDismantle::OnBuildGunModeChanged_Implementation, GetMutableDefault<UFGBuildGunStateDismantle>(),
                                 [](auto &, UFGBuildGunStateDismantle *, TSubclassOf<UFGBuildGunModeDescriptor>) { ApplyDismantleLimit(); });
        // Every machine with the chainsaw in hand: the player's own times the cut, the host clears the plants.
        SUBSCRIBE_METHOD_VIRTUAL(AFGChainsaw::Tick, GetMutableDefault<AFGChainsaw>(), [](auto &, AFGChainsaw *Saw, float) { TuneChainsaw(Saw); });
        SUBSCRIBE_METHOD_VIRTUAL(AFGHoverPack::Tick, GetMutableDefault<AFGHoverPack>(), [](auto &, AFGHoverPack *Pack, float) { TuneHoverPack(Pack); });
        // The host gives a player who died their health back in here. Only for that long: the game writes the value to the save.
        SUBSCRIBE_METHOD_VIRTUAL(AFGCharacterPlayer::PossessedBy, GetMutableDefault<AFGCharacterPlayer>(), [](auto &Scope, AFGCharacterPlayer *Player, AController *Controller) {
            if (UFGHealthComponent *Health = Player->GetHealthComponent())
            {
                const TGuardValue<float> Share(Health->mRespawnHealthFactor, FMath::Max(Health->mRespawnHealthFactor, CurrentSettings[RespawnHealth] / 100.f));
                Scope(Player, Controller);
            }
        });
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGItemPickup::BeginPlay, GetMutableDefault<AFGItemPickup>(), [](AFGItemPickup *Plant) {
            if (CurrentSettings[Regrowth] < 100.f)
                SetRegrowth(Plant);
        });
        // Someone joined, respawned or was loaded with the save.
        SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGCharacterPlayer::BeginPlay, GetMutableDefault<AFGCharacterPlayer>(), [](AFGCharacterPlayer *Player) {
            ScaleSpeeds(Player);
            SetReachAndRadiation(Player);
            TuneTubes(Player);
            if (Player->HasAuthority())
                for (TActorIterator<AHypertweaksSubsystem> It(Player->GetWorld()); It; ++It)
                    It->FitSlots(Player);
        });
        if (UInputAction *Key = IsRunningDedicatedServer() ? nullptr : LoadKey())
            SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGCharacterPlayer::SetupPlayerInputComponent, GetMutableDefault<AFGCharacterPlayer>(), [Key](AFGCharacterPlayer *Player, UInputComponent *Component) {
                if (auto *Input = Cast<UEnhancedInputComponent>(Component))
                    Input->BindActionValueLambda(Key, ETriggerEvent::Started, [Weak = TWeakObjectPtr<AFGCharacterPlayer>(Player)](const FInputActionValue &) {
                        const auto *Movement = Weak.IsValid() ? Cast<UFGCharacterMovementComponent>(Weak->GetCharacterMovement()) : nullptr;
                        auto *Controller = Weak.IsValid() ? Cast<AFGPlayerController>(Weak->GetController()) : nullptr;
                        if (CurrentSettings[TubeExit] != 0.f && Movement && Movement->IsInHyperPipe() && Controller)
                            if (auto *Remote = Controller->GetRemoteCallObjectOfClass<UHypertweaksRemoteCallObject>())
                                Remote->Server_LeaveTube();
                    });
            });
    }

    // The key scripts/make-assets.py makes, put where the game looks for keys (as Hyperdepot does).
    static UInputAction *LoadKey()
    {
        auto *Action = LoadObject<UInputAction>(nullptr, TEXT("/Hypertweaks/Inputs/IA_HypertweaksLeaveTube.IA_HypertweaksLeaveTube"));
        if (!Action)
        {
            UE_LOG(LogHypertweaks, Error, TEXT("Could not load the key that leaves a hypertube; it will do nothing"));
            return nullptr;
        }
        Action->AddToRoot();
        // The game looks child key contexts up once, through the asset manager, and skips any whose parent is not loaded at
        // that moment: keep the parent loaded, and add our folder to where the asset manager looks.
        if (UObject *Parent = LoadObject<UFGInputMappingContext>(nullptr, TEXT("/Game/FactoryGame/Inputs/Player/MC_PlayerActions.MC_PlayerActions")))
            Parent->AddToRoot();
        UAssetManager::Get().ScanPathsForPrimaryAssets(TEXT("FGChildInputMappingContext"), {TEXT("/Hypertweaks/Inputs")}, UFGChildInputMappingContext::StaticClass(), false);
        return Action;
    }
};

void UHypertweaksRemoteCallObject::Server_LeaveTube_Implementation()
{
    const AFGPlayerController *Player = GetOuterAFGPlayerController();
    FHypertweaksAccess::LeaveTube(Player ? Cast<AFGCharacterPlayer>(Player->GetPawn()) : nullptr);
}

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
    UClass *const Headings[HeadingCount] = {UHypertweaksInventoryCategory::StaticClass(),
                                            UHypertweaksHealthCategory::StaticClass(),
                                            UHypertweaksProgressCategory::StaticClass(),
                                            UHypertweaksBuildingCategory::StaticClass(),
                                            UHypertweaksMovementCategory::StaticClass(),
                                            UHypertweaksTravelCategory::StaticClass(),
                                            UHypertweaksWorldCategory::StaticClass(),
                                            UHypertweaksChainsawCategory::StaticClass()};
    const EHeading Heading = SettingInfo[Index].Heading;
    // Sorted by heading first, as the page shows the headings in the order their settings come.
    Setting->WidgetsToCreate = {FSettingsWidgetLocationDescriptor(UHypertweaksSettingsCategory::StaticClass(), Headings[Heading], nullptr,
                                                                  float(Heading * SettingCount + Index))};
    Setting->ApplyType = UFGUserSettingApplyType::StaticClass();
    Setting->DisplayName = Name;
    Setting->ToolTip = Tip;
    if (Index == NodePurity || SettingInfo[Index].Max == 1.f)
    {
        auto *Selector = NewObject<UFGUserSetting_IntSelector>(Setting);
        TArray<FText> Names = {NSLOCTEXT("Hypertweaks", "Off", "Off"), NSLOCTEXT("Hypertweaks", "On", "On")};
        if (Index == NodePurity)
            Names = {NSLOCTEXT("Hypertweaks", "PurityMap", "As on the map"), NSLOCTEXT("Hypertweaks", "PurityImpure", "All impure"),
                     NSLOCTEXT("Hypertweaks", "PurityNormal", "All normal"), NSLOCTEXT("Hypertweaks", "PurityPure", "All pure")};
        Selector->IntegerSelectionValues.Reset(); // a new one comes with the game's graphics quality choices
        for (int32 Value = 0; Value < Names.Num(); ++Value)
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

UHypertweaksGameInstanceModule::UHypertweaksGameInstanceModule()
{
    bRootModule = true;
    RemoteCallObjects.Add(UHypertweaksRemoteCallObject::StaticClass());
}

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
        SessionSettings.Add(MakeSetting(this, ResearchTime, NSLOCTEXT("Hypertweaks", "ResearchName", "MAM research time (%)"),
                                        NSLOCTEXT("Hypertweaks", "ResearchTip",
                                                  "How long research in the MAM takes, hard drives included. 100 is the game's own time, 0 is instant. Applies to research you start afterwards.")));
        SessionSettings.Add(MakeSetting(this, CraftSpeed, NSLOCTEXT("Hypertweaks", "CraftName", "Hand crafting speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "CraftTip", "How fast you craft at the Craft Bench and Equipment Workshop. 100 is the game's own speed. Recipes cost the same.")));
        SessionSettings.Add(MakeSetting(this, LiftHeight, NSLOCTEXT("Hypertweaks", "LiftName", "Highest conveyor lift (m)"),
                                        NSLOCTEXT("Hypertweaks", "LiftTip",
                                                  "How tall a single conveyor lift can be built. Anything below the game's own limit of about 48 m changes nothing. Lifts "
                                                  "already built stay if you lower it.")));
        SessionSettings.Add(MakeSetting(this, NodePurity, NSLOCTEXT("Hypertweaks", "PurityName", "Resource node purity"),
                                        NSLOCTEXT("Hypertweaks", "PurityTip",
                                                  "Gives every resource node, well and geyser the same purity, in saves you have already started too. Nodes whose purity "
                                                  "the game's own node settings changed when the save was created keep it.")));
        SessionSettings.Add(MakeSetting(this, DayLength, NSLOCTEXT("Hypertweaks", "DayName", "Day length (%)"),
                                        NSLOCTEXT("Hypertweaks", "DayTip", "How long daytime lasts. 100 is the game's own length.")));
        SessionSettings.Add(MakeSetting(this, NightLength, NSLOCTEXT("Hypertweaks", "NightName", "Night length (%)"),
                                        NSLOCTEXT("Hypertweaks", "NightTip", "How long the night lasts. 100 is the game's own length, 0 passes in about 3 seconds.")));
        SessionSettings.Add(MakeSetting(this, SplineLength, NSLOCTEXT("Hypertweaks", "SplineName", "Longest belt, pipe and rail (m)"),
                                        NSLOCTEXT("Hypertweaks", "SplineTip",
                                                  "How long a single conveyor belt, pipe, hypertube or railway track can be built. Anything below the game's own limits (56 m for belts and pipes, 100 m for hypertubes and rails) changes nothing. What is already built stays if you lower it.")));
        SessionSettings.Add(MakeSetting(this, NoPoles, NSLOCTEXT("Hypertweaks", "PolesName", "Belts without poles"),
                                        NSLOCTEXT("Hypertweaks", "PolesTip",
                                                  "Placing a conveyor belt doesn't build or charge for the poles and wall or ceiling mounts at its ends. Poles already built stay, and you can still build them on their own.")));
        SessionSettings.Add(MakeSetting(this, NoPipeSupports, NSLOCTEXT("Hypertweaks", "SupportsName", "Pipes without supports"),
                                        NSLOCTEXT("Hypertweaks", "SupportsTip",
                                                  "Placing a pipe or hypertube doesn't build or charge for the supports and wall mounts at its ends. Supports already built stay, and you can still build them on their own.")));
        SessionSettings.Add(MakeSetting(this, WireLength, NSLOCTEXT("Hypertweaks", "WireName", "Longest power line (m)"),
                                        NSLOCTEXT("Hypertweaks", "WireTip",
                                                  "How long a single power line can be built. Anything below the game's own limits (100 m, or 300 m between power towers) changes nothing. Lines already built stay if you lower it.")));
        SessionSettings.Add(MakeSetting(this, PowerLinks, NSLOCTEXT("Hypertweaks", "LinksName", "Power lines per connection"),
                                        NSLOCTEXT("Hypertweaks", "LinksTip",
                                                  "How many power lines fit on each power pole, machine and other power connection. One that already takes more keeps its own limit. 0 is off. Lines already built stay if you lower it.")));
        SessionSettings.Add(MakeSetting(this, DismantleLimit, NSLOCTEXT("Hypertweaks", "DismantleName", "Mass dismantle limit"),
                                        NSLOCTEXT("Hypertweaks", "DismantleTip",
                                                  "How many things you can select to dismantle at once. Anything below the game's own limit of 50 changes nothing. Applies the next time you switch to dismantling.")));
        SessionSettings.Add(MakeSetting(this, MoveSpeed, NSLOCTEXT("Hypertweaks", "SpeedName", "Movement speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "SpeedTip", "How fast players walk and sprint. 100 is the game's own speed.")));
        SessionSettings.Add(MakeSetting(this, JumpHeight, NSLOCTEXT("Hypertweaks", "JumpName", "Jump height (%)"),
                                        NSLOCTEXT("Hypertweaks", "JumpTip", "How high players jump. 100 is the game's own height.")));
        SessionSettings.Add(MakeSetting(this, LadderSpeed, NSLOCTEXT("Hypertweaks", "LadderName", "Ladder speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "LadderTip", "How fast players climb ladders. 100 is the game's own speed.")));
        SessionSettings.Add(MakeSetting(this, ZiplineSpeed, NSLOCTEXT("Hypertweaks", "ZiplineName", "Zipline speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "ZiplineTip", "How fast players ride ziplines. 100 is the game's own speed.")));
        SessionSettings.Add(MakeSetting(this, FlySpeed, NSLOCTEXT("Hypertweaks", "FlyName", "Flying speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "FlyTip", "How fast players fly with a hoverpack or in the game's flight mode. 100 is the game's own speed. Jetpacks don't change.")));
        SessionSettings.Add(MakeSetting(this, SawRadius, NSLOCTEXT("Hypertweaks", "SawRadiusName", "Chainsaw clearing radius (%)"),
                                        NSLOCTEXT("Hypertweaks", "SawRadiusTip",
                                                  "How far around a tree the chainsaw also clears plants. 100 is the game's own radius.")));
        SessionSettings.Add(MakeSetting(this, SawTime, NSLOCTEXT("Hypertweaks", "SawTimeName", "Chainsaw cutting time (%)"),
                                        NSLOCTEXT("Hypertweaks", "SawTimeTip",
                                                  "How long the chainsaw takes to cut down a tree. 100 is the game's own time, 0 is almost instant.")));
        SessionSettings.Add(MakeSetting(this, SawFuel, NSLOCTEXT("Hypertweaks", "SawFuelName", "Chainsaw burns any fuel"),
                                        NSLOCTEXT("Hypertweaks", "SawFuelTip", "When you run out of the chainsaw's own fuel it burns any other solid or packaged fuel you carry, the weakest first. It never takes nuclear fuel rods.")));
        SessionSettings.Add(MakeSetting(this, Reach, NSLOCTEXT("Hypertweaks", "ReachName", "Reach (%)"),
                                        NSLOCTEXT("Hypertweaks", "ReachTip", "How far away you can use, open and pick up things. 100 is the game's own reach. Building and dismantling don't change.")));
        SessionSettings.Add(MakeSetting(this, RadiationDamage, NSLOCTEXT("Hypertweaks", "RadiationName", "Radiation damage (%)"),
                                        NSLOCTEXT("Hypertweaks", "RadiationTip", "Damage players take from radiation. 100 is the game's own, 0 is none.")));
        SessionSettings.Add(MakeSetting(this, Regrowth, NSLOCTEXT("Hypertweaks", "RegrowthName", "Plant regrowth time (%)"),
                                        NSLOCTEXT("Hypertweaks", "RegrowthTip", "How long berries, nuts, mushrooms and other plants you pick take to grow back. 100 is the game's own time, 0 is the next day. No days pass while the time is locked.")));
        SessionSettings.Add(MakeSetting(this, RespawnHealth, NSLOCTEXT("Hypertweaks", "RespawnName", "Health after dying (%)"),
                                        NSLOCTEXT("Hypertweaks", "RespawnTip", "How much health players come back with after dying. Anything below the game's own amount changes nothing. Being revived by another player doesn't change.")));
        SessionSettings.Add(MakeSetting(this, FineRotation, NSLOCTEXT("Hypertweaks", "FineRotationName", "Rotate foundations by 1°"),
                                        NSLOCTEXT("Hypertweaks", "FineRotationTip", "Foundations and ramps turn one degree at a time while you hold the key that snaps to guidelines and scroll. Applies the next time you pick a building.")));
        SessionSettings.Add(MakeSetting(this, ZoopLength, NSLOCTEXT("Hypertweaks", "ZoopName", "Longest zoop"),
                                        NSLOCTEXT("Hypertweaks", "ZoopTip", "How many buildings one zoop can place in a row. Anything below the game's own limit changes nothing. 0 is off. A big zoop can freeze the game for a moment. Applies the next time you pick a building.")));
        SessionSettings.Add(MakeSetting(this, TwoWayZoop, NSLOCTEXT("Hypertweaks", "TwoWayName", "Zoop two ways at once"),
                                        NSLOCTEXT("Hypertweaks", "TwoWayTip", "Zoop foundations, ramps and walkways forward and sideways at the same time, and walls sideways and up, to place a whole floor or wall in one go. Applies the next time you pick a building.")));
        SessionSettings.Add(MakeSetting(this, TubeSpeed, NSLOCTEXT("Hypertweaks", "TubeSpeedName", "Hypertube lowest speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "TubeSpeedTip", "The slowest you can go in a hypertube, which is also how fast you climb in one. 100 is the game's own speed.")));
        SessionSettings.Add(MakeSetting(this, TubeAcceleration, NSLOCTEXT("Hypertweaks", "TubeAccelerationName", "Hypertube acceleration (%)"),
                                        NSLOCTEXT("Hypertweaks", "TubeAccelerationTip", "How quickly hypertubes speed you up. 100 is the game's own.")));
        SessionSettings.Add(MakeSetting(this, TubeGravity, NSLOCTEXT("Hypertweaks", "TubeGravityName", "Hypertube gravity (%)"),
                                        NSLOCTEXT("Hypertweaks", "TubeGravityTip", "How much you slow down going up and speed up going down in a hypertube. 100 is the game's own, 0 is not at all.")));
        SessionSettings.Add(MakeSetting(this, TubeFriction, NSLOCTEXT("Hypertweaks", "TubeFrictionName", "Hypertube friction (%)"),
                                        NSLOCTEXT("Hypertweaks", "TubeFrictionTip", "How much hypertubes slow you down as you go faster. 100 is the game's own, 0 is not at all.")));
        SessionSettings.Add(MakeSetting(this, TubeBends, NSLOCTEXT("Hypertweaks", "TubeBendsName", "Hypertube slowdown in bends (%)"),
                                        NSLOCTEXT("Hypertweaks", "TubeBendsTip", "How much bends slow you down in a hypertube. 100 is the game's own, 0 is not at all.")));
        SessionSettings.Add(MakeSetting(this, TubeExit, NSLOCTEXT("Hypertweaks", "TubeExitName", "Leave hypertubes anywhere"),
                                        NSLOCTEXT("Hypertweaks", "TubeExitTip", "Press K inside a hypertube to drop out of it right there. You can change the key in the game's key settings.")));
        SessionSettings.Add(MakeSetting(this, HoverRange, NSLOCTEXT("Hypertweaks", "HoverRangeName", "Hoverpack power range (%)"),
                                        NSLOCTEXT("Hypertweaks", "HoverRangeTip", "How far from a power connection the hoverpack still works. 100 is the game's own range.")));
        SessionSettings.Add(MakeSetting(this, HoverAcceleration, NSLOCTEXT("Hypertweaks", "HoverAccelerationName", "Hoverpack acceleration (%)"),
                                        NSLOCTEXT("Hypertweaks", "HoverAccelerationTip", "How quickly the hoverpack gets up to speed, on top of the flying speed setting. 100 is the game's own.")));
        SessionSettings.Add(MakeSetting(this, HoverSprint, NSLOCTEXT("Hypertweaks", "HoverSprintName", "Hoverpack sprint speed (%)"),
                                        NSLOCTEXT("Hypertweaks", "HoverSprintTip", "How fast the hoverpack flies while you sprint, on top of the flying speed setting. 100 is the game's own.")));
        SessionSettings.Add(MakeSetting(this, HoverBraking, NSLOCTEXT("Hypertweaks", "HoverBrakingName", "Hoverpack braking (%)"),
                                        NSLOCTEXT("Hypertweaks", "HoverBrakingTip", "How quickly the hoverpack stops when you let go. 100 is the game's own. Higher drifts less, but also lowers the top speed unless you raise the acceleration too.")));
        SessionSettings.Add(MakeSetting(this, NoGrass, NSLOCTEXT("Hypertweaks", "NoGrassName", "No grass under buildings"),
                                        NSLOCTEXT("Hypertweaks", "NoGrassTip", "Grass and small plants no longer grow through foundations, machines and other buildings. They come back when you dismantle or turn this off. Plants on cliffs and rocks stay.")));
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
    mChatCommands.Add(AHypertweaksTimeCommand::StaticClass());
    mChatCommands.Add(AHypertweaksWeatherCommand::StaticClass());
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
    DOREPLIFETIME(AHypertweaksSubsystem, bTimeLocked);
    DOREPLIFETIME(AHypertweaksSubsystem, Weather);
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
    if (bTimeLocked)
        LockTime(true);
    // Next tick: every node, miner and player loaded with the save has begun play by then.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &AHypertweaksSubsystem::Apply));
    if (Weather != EHypertweaksWeather::Auto) // the sky has begun play by then too, and brought back the weather it was saved with
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this] { SetWeather(Weather); }));
#if HYPERTWEAKS_SELFTEST
    static FTimerHandle TestTimer;
    GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this] { FHypertweaksSelfTest::Run(this); }), 20.f, false);
#endif
}

void AHypertweaksSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
    MapPurity.Reset();
    ClearGrass();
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
    {
        ApplySlots();
        const bool bOwnTime = CurrentSettings[DayLength] == 100.f && CurrentSettings[NightLength] == 100.f;
        if (AFGTimeOfDaySubsystem *Time = AFGTimeOfDaySubsystem::Get(GetWorld()); Time && (bTimeChanged || !bOwnTime))
        {
            FHypertweaksAccess::SetDayAndNight(Time);
            bTimeChanged = !bOwnTime;
        }
        if (bRegrowthChanged || CurrentSettings[Regrowth] < 100.f)
            for (TActorIterator<AFGItemPickup> It(GetWorld()); It; ++It)
                FHypertweaksAccess::SetRegrowth(*It);
        bRegrowthChanged = CurrentSettings[Regrowth] < 100.f;
    }
    ApplyPurity();
    ApplySpeeds();
    if (CurrentSettings[NoGrass] == 0.f)
        ClearGrass();
    else if (!IsRunningDedicatedServer() && !GrassTimer.IsValid()) // a server draws no grass
        GetWorldTimerManager().SetTimer(GrassTimer, this, &AHypertweaksSubsystem::UpdateGrass, 2.f, true, 0.1f);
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

// Every machine does this for itself, as each moves its own player and the host checks it.
void AHypertweaksSubsystem::ApplySpeeds()
{
    for (TActorIterator<AFGCharacterPlayer> It(GetWorld()); It; ++It)
    {
        FHypertweaksAccess::ScaleSpeeds(*It);
        FHypertweaksAccess::SetReachAndRadiation(*It);
        FHypertweaksAccess::TuneTubes(*It);
    }
}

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
