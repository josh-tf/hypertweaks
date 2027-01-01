// In-game checks for every setting, on a dedicated server with nobody on it. Test builds only: scripts/self-test.sh.
#include "Buildables/FGBuildableResourceExtractorBase.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Command/ChatCommandLibrary.h"
#include "Equipment/FGBuildGun.h"
#include "FGBuildableSubsystem.h"
#include "Grass.h"
#include "FGJumpingStilts.h"
#include "FGPowerConnectionComponent.h"
#include "FGRecipe.h"
#include "FGRecipeManager.h"
#include "FGSkySphere.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "Hologram/FGHologram.h"
#include "InstancedFoliageActor.h"

struct FHypertweaksSelfTest
{
    static inline int32 Failures = 0;
    static void Check(bool bPass, const FString &What)
    {
        Failures += !bPass;
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST %s %s"), bPass ? TEXT("pass") : TEXT("FAIL"), *What);
    }
    static void Set(AHypertweaksSubsystem *Mod, ESetting Index, float Value)
    {
        CurrentSettings[Index] = Value;
        Mod->Apply();
    }
    static FString Purities(UWorld *World)
    {
        int32 Count[4] = {};
        for (TActorIterator<AFGResourceNode> It(World); It; ++It)
            if (!It->IsA<AFGResourceDeposit>())
                ++Count[FMath::Min<int32>(It->GetResourcePurity(), 3)];
        return FString::Printf(TEXT("%d impure, %d normal, %d pure"), Count[0], Count[1], Count[2]);
    }
    template <class T> static T *SpawnEquipment(UWorld *World, AFGCharacterPlayer *Player)
    {
        TArray<UClass *> Items;
        GetDerivedClasses(UFGEquipmentDescriptor::StaticClass(), Items);
        for (UClass *Item : Items)
            if (UClass *Class = UFGEquipmentDescriptor::GetEquipmentClass(Item); Class && Class->IsChildOf<T>())
            {
                FActorSpawnParameters Params;
                Params.Owner = Player;
                Params.Instigator = Player;
                return World->SpawnActor<T>(Class, Player->GetActorTransform(), Params);
            }
        return nullptr;
    }
    // Sorted as the page sorts them, the settings come in one block per heading.
    static void Headings()
    {
        TArray<FSettingsWidgetLocationDescriptor> Places;
        for (TObjectIterator<UHypertweaksGameInstanceModule> Module; Module; ++Module) // the running one: the default object has no settings
            for (const USMLSessionSetting *Setting : Module->SessionSettings)
                Places.Append(Setting->WidgetsToCreate);
        Places.Sort([](const auto &A, const auto &B) { return A.MenuPriority < B.MenuPriority; });
        TArray<FString> Names;
        for (const FSettingsWidgetLocationDescriptor &Place : Places)
            if (const FString Name = UFGCategory::GetCategoryName(Place.SubCategoryClass).ToString(); Names.IsEmpty() || Names.Last() != Name)
                Names.Add(Name);
        Check(Places.Num() == SettingCount && Names.Num() == HeadingCount, FString::Printf(TEXT("%d settings under %d headings: %s"), Places.Num(), Names.Num(), *FString::Join(Names, TEXT(", "))));
    }
    // Shorter than the game's cap, longer than it, and longer with the setting raised.
    template <class T> static void Length(AHypertweaksSubsystem *Mod, const TCHAR *Name, float Short, float Long, UClass *Reason)
    {
        UClass *Recipe = LoadClass<UFGRecipe>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Recipes/Buildings/%s.%s_C"), Name, Name));
        auto TooLong = [&](float Setting, float Metres) {
            CurrentSettings[SplineLength] = Setting;
            T *Hologram = Recipe ? Cast<T>(AFGHologram::SpawnHologramFromRecipe(Recipe, Mod, FVector(0., 0., 50000.))) : nullptr;
            const int32 Result = Hologram ? FHypertweaksAccess::TooLong(Hologram, Metres, Reason) : -1;
            if (Hologram)
            {
                UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST %s set to %.0f m, %.0f m long: %s cm"), Name, Setting, Metres, *FHypertweaksAccess::Caps(Hologram));
                Hologram->Destroy();
            }
            CurrentSettings[SplineLength] = 0.f;
            return Result;
        };
        const int32 Results[] = {TooLong(0.f, Short), TooLong(0.f, Long), TooLong(10.f, Short), TooLong(Long + 1.f, Long), TooLong(Long - 10.f, Long)};
        Check(Results[0] == 0 && Results[1] == 1 && Results[2] == 0 && Results[3] == 0 && Results[4] == 1,
              FString::Printf(TEXT("%s too long? %.0f m %d, %.0f m %d; set to 10 m: %.0f m %d; set just above: %d, just below: %d"), Name, Short, Results[0], Long,
                              Results[1], Short, Results[2], Results[3], Results[4]));
    }
    template <class T> static void Supports(AHypertweaksSubsystem *Mod, const TCHAR *Name, const TCHAR *Pole, ESetting Setting, ESetting Other)
    {
        auto Load = [](const TCHAR *Recipe) { return LoadClass<UFGRecipe>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Recipes/Buildings/%s.%s_C"), Recipe, Recipe)); };
        UClass *Recipe = Load(Name), *PoleRecipe = Load(Pole);
        Check(Recipe && PoleRecipe, FString::Printf(TEXT("found %s and %s"), Name, Pole));
        if (!Recipe || !PoleRecipe)
            return;
        AFGRecipeManager::Get(Mod->GetWorld())->AddAvailableRecipe(PoleRecipe);
        auto Build = [&](float Value, float OtherValue) {
            CurrentSettings[Setting] = Value;
            CurrentSettings[Other] = OtherValue;
            auto *Hologram = Cast<T>(AFGHologram::SpawnHologramFromRecipe(Recipe, Mod, FVector(0., 0., 50000.)));
            const FIntPoint Result = Hologram ? FHypertweaksAccess::BuildOnPoles(Hologram) : FIntPoint(-3, 0);
            if (Hologram)
                Hologram->Destroy();
            CurrentSettings[Setting] = CurrentSettings[Other] = 0.f;
            return Result;
        };
        const FIntPoint With = Build(0.f, 1.f), Without = Build(1.f, 0.f);
        Check(With.X == 2 && Without.X == 0 && Without.Y > 0 && Without.Y < With.Y,
              FString::Printf(TEXT("%s builds %d supports and costs %d items; without them %d and %d"), Name, With.X, With.Y, Without.X, Without.Y));
    }
    // The weather there is, and how many weathers there are: one that ends stays for a second.
    static FString Sky(AHypertweaksSubsystem *Mod)
    {
        TActorIterator<AFGSkySphere> It(Mod->GetWorld());
        return It ? FString::Printf(TEXT("%s%s"), *GetNameSafe(It->CurrentWeatherReaction ? It->CurrentWeatherReaction->GetClass() : nullptr), It->bLockWeatherState ? TEXT(" held") : TEXT("")) : TEXT("no sky");
    }
    static int32 Weathers(UWorld *World)
    {
        int32 Count = 0;
        for (TActorIterator<AFGWeatherReaction> It(World); It; ++It)
            ++Count;
        return Count;
    }
    static bool PassDay(AFGTimeOfDaySubsystem *Time)
    {
        const int32 Days = Time->GetPassedDays();
        Time->SetDaySeconds(86399.f);
        for (int32 Tick = 0; Tick < 100 && Time->GetPassedDays() == Days; ++Tick)
            Time->Tick(0.1f);
        return Time->GetPassedDays() == Days + 1;
    }
    static float Heal(AFGCharacterPlayer *Player, float Seconds)
    {
        const float Before = Player->GetHealthComponent()->GetCurrentHealth();
        Player->TickHealthGeneration(Seconds);
        return Player->GetHealthComponent()->GetCurrentHealth() - Before;
    }

    static UClass *Foundation() { return LoadClass<UFGRecipe>(nullptr, TEXT("/Game/FactoryGame/Recipes/Buildings/Foundations/Recipe_Foundation_8x1_01.Recipe_Foundation_8x1_01_C")); }
    // One preview of each kind that zoops: how far it goes, and whether two ways fill a whole rectangle.
    static void Zoops(AHypertweaksSubsystem *Mod)
    {
        const auto Distinct = [](const TArray<FTransform> &All) {
            TSet<FIntVector> Places = {FIntVector::ZeroValue}; // the first one, which is not in the list
            for (const FTransform &One : All)
                Places.Add(FIntVector(One.GetLocation().GridSnap(1.)));
            return Places.Num();
        };
        TSet<UClass *> Kinds;
        const auto Test = [&](UClass *Recipe) {
            const auto Make = [&](float Longest, float TwoWays) {
                CurrentSettings[ZoopLength] = Longest;
                CurrentSettings[TwoWayZoop] = CurrentSettings[FineRotation] = TwoWays;
                auto *Hologram = Cast<AFGBuildableHologram>(AFGHologram::SpawnHologramFromRecipe(Recipe, Mod, FVector(0., 0., 50000.)));
                return Hologram;
            };
            AFGBuildableHologram *Own = Make(0.f, 0.f);
            const bool bWall = Own && Own->IsA<AFGWallHologram>();
            UClass *Kind = !Own ? nullptr : bWall ? AFGWallHologram::StaticClass() : Own->IsA<AFGWalkwayHologram>() ? AFGWalkwayHologram::StaticClass() : Own->IsA<AFGRampHologram>() ? AFGRampHologram::StaticClass() : Own->IsA<AFGFoundationHologram>() ? AFGFoundationHologram::StaticClass() : nullptr;
            const bool bSideways = Own && FHypertweaksAccess::ZoopsSideways(Own);
            if (Kind && Own->GetMaxZoopAmount() > 0 && !bSideways)
                UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST the game does not zoop %s sideways"), *Recipe->GetName());
            if (!Kind || !bSideways || Own->GetMaxZoopAmount() <= 0 || Kinds.Contains(Kind))
            {
                if (Own)
                    Own->Destroy();
                return;
            }
            Kinds.Add(Kind);
            const FString Name = Recipe->GetName();
            const int32 Most = Own->GetMaxZoopAmount();
            const FIntVector Way = bWall ? FIntVector(0, 3, 2) : FIntVector(3, 2, 0);
            const int32 OwnRow = Distinct(FHypertweaksAccess::Zoop(Own, FIntVector(0, 1000, 0)));
            const int32 OwnBoth = Distinct(FHypertweaksAccess::Zoop(Own, Way));
            AFGBuildableHologram *Longer = Make(30.f, 0.f), *Shorter = Make(2.f, 0.f), *Both = Make(30.f, 1.f);
            const int32 Row = Distinct(FHypertweaksAccess::Zoop(Longer, FIntVector(0, 1000, 0)));
            const TArray<FTransform> Grid = FHypertweaksAccess::Zoop(Both, Way);
            Check(OwnRow == Most + 1 && Row == 30 && Shorter->GetMaxZoopAmount() == Most, FString::Printf(TEXT("%s (%s) zoops %d, set to 30 %d, set to 2 %d"), *Name, *Kind->GetName(), OwnRow, Row, Shorter->GetMaxZoopAmount() + 1));
            Check(Grid.Num() == 11 && Distinct(Grid) == 12, FString::Printf(TEXT("%s zooped 4 by 3: %d buildings on %d places, without the setting on %d"), *Name, Grid.Num() + 1, Distinct(Grid), OwnBoth));
            const int32 Line = Distinct(FHypertweaksAccess::Zoop(Both, FIntVector(0, 4, 0)));
            Check(Line == 5, FString::Printf(TEXT("%s one way still makes a line: %d"), *Name, Line));
            if (Kind == AFGFoundationHologram::StaticClass())
            {
                auto *Floor = CastChecked<AFGFoundationHologram>(Both), *Plain = CastChecked<AFGFoundationHologram>(Own);
                const FVector Spot(3 * 800., -2 * 800., 0.);
                const int32 Aimed = FHypertweaksAccess::ZoopTo(Floor, Spot).Num() + 1;
                CurrentSettings[TwoWayZoop] = 0.f;
                const int32 OwnAimed = FHypertweaksAccess::ZoopTo(Plain, Spot).Num() + 1;
                CurrentSettings[TwoWayZoop] = 1.f;
                Check(Aimed == 12 && OwnAimed < 12, FString::Printf(TEXT("aiming 3 forward and 2 left makes %d foundations, without the setting %d"), Aimed, OwnAimed));
                const int32 Far = FHypertweaksAccess::ZoopTo(Floor, FVector(500000., 500000., 0.)).Num() + 1;
                Check(Far == 900, FString::Printf(TEXT("aiming very far makes %d, 30 by 30"), Far));
                Check(FHypertweaksAccess::FineStep(Floor) == 1 && FHypertweaksAccess::FineStep(Plain) > 1, FString::Printf(TEXT("fine rotation by %d degrees, set %d"), FHypertweaksAccess::FineStep(Plain), FHypertweaksAccess::FineStep(Floor)));
            }
            for (AFGBuildableHologram *One : {Own, Longer, Shorter, Both})
                One->Destroy();
        };
        Test(Foundation());
        TArray<UClass *> Recipes;
        GetDerivedClasses(UFGRecipe::StaticClass(), Recipes);
        for (UClass *Recipe : Recipes)
            if (const FString Name = Recipe->GetName(); Kinds.Num() < 4 && !Name.StartsWith(TEXT("SKEL_")) && (Name.Contains(TEXT("Ramp")) || Name.Contains(TEXT("Wall")) || Name.Contains(TEXT("Walk"))))
                Test(Recipe);
        CurrentSettings[ZoopLength] = CurrentSettings[TwoWayZoop] = CurrentSettings[FineRotation] = 0.f;
        Check(Kinds.Num() == 4, FString::Printf(TEXT("tested %d of 4 kinds of building that zoop two ways"), Kinds.Num()));
    }
    // The map's own plants, which a server has too: a foundation on one of each, dismantled, built again, and the setting off.
    static void Plants(AHypertweaksSubsystem *Mod, UClass *FloorClass, FFactoryCustomizationData &Paint)
    {
        UWorld *World = Mod->GetWorld();
        auto *Light = AFGLightweightBuildableSubsystem::Get(World);
        double Slowest = 0.;
        const auto Update = [&] {
            const double Start = FPlatformTime::Seconds();
            Mod->UpdateGrass();
            const double Took = (FPlatformTime::Seconds() - Start) * 1000.;
            Slowest = FMath::Max(Slowest, Took);
            return Took;
        };
        const double First = Update();
        Slowest = 0.;
        for (const TCHAR *Name : {TEXT("SM_Fern_01"), TEXT("SM_Yucca_02"), TEXT("SM_LowerVegetation_CoverGround_01"), TEXT("SM_Kapok_01")})
        {
            UHierarchicalInstancedStaticMeshComponent *Kind = nullptr;
            for (TActorIterator<AInstancedFoliageActor> It(World); It && !Kind; ++It)
            {
                TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent *> All(*It);
                for (auto *Each : All)
                    if (GetNameSafe(Each->GetStaticMesh()) == Name && Each->PerInstanceSMData.Num() > 10)
                        Kind = Each;
            }
            if (!Kind)
            {
                Check(false, FString::Printf(TEXT("found %s on the map"), Name));
                continue;
            }
            const TArray<FInstancedStaticMeshInstanceData> Was = Kind->PerInstanceSMData;
            const FVector Place = Kind->GetComponentTransform().TransformPosition(Was[0].Transform.GetOrigin());
            const auto AddFloor = [&] {
                FRuntimeBuildableInstanceData New(FTransform(Place), Paint, Foundation(), nullptr); // a used one still points at what was dismantled
                return Light->AddFromBuildableInstanceData(FloorClass, New);
            };
            // Hidden, hidden away from the floor, and not as the map has it in some other way.
            const auto Look = [&] {
                FIntVector Count(0);
                for (int32 Index = 0; Index < Was.Num(); ++Index)
                {
                    const FMatrix &Now = Kind->PerInstanceSMData[Index].Transform;
                    const FVector Away = (Kind->GetComponentTransform().TransformPosition(Now.GetOrigin()) - Place).GetAbs();
                    if (Now.GetScaledAxis(EAxis::Z).Size() < 1e-3)
                        ++(Away.X < 401. && Away.Y < 401. ? Count.X : Count.Y);
                    else
                        Count.Z += !Now.Equals(Was[Index].Transform, 1e-3);
                }
                return Count;
            };
            int32 Floor = AddFloor();
            Update();
            const FIntVector Built = Look();
            Light->RemoveByInstanceIndex(FloorClass, Floor);
            Update();
            const FIntVector Dismantled = Look();
            Floor = AddFloor();
            Update();
            const FIntVector Rebuilt = Look();
            Mod->ClearGrass();
            const FIntVector Off = Look();
            Light->RemoveByInstanceIndex(FloorClass, Floor);
            Update();
            const bool bTree = Kind->GetStaticMesh()->GetBounds().BoxExtent.GetMax() > 300.;
            Check((bTree ? Built.X == 0 : Built.X > 0) && Built.Y == 0 && Built.Z == 0 && Dismantled.IsZero() && Rebuilt == Built && Off.IsZero(),
                  FString::Printf(TEXT("%d of %d %s under a foundation hidden (beside it, changed: %d, %d), dismantled %s, built again %d, setting off %s"), Built.X, Was.Num(), Name, Built.Y, Built.Z, *Dismantled.ToString(), Rebuilt.X, *Off.ToString()));
        }
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST plants: the first look took %.1f ms, the slowest after building %.1f ms, with %d cells"), First, Slowest, Mod->Plants.Num());
    }
    // Server or not: which boxes there would be. Whether grass goes can only be seen in the game.
    static void Grass(AHypertweaksSubsystem *Mod)
    {
        const FBox Size(FVector(-400., -400., 0.), FVector(400., 400., 100.));
        const auto Area = [](const TArray<FBox> &Boxes) {
            double Sum = 0.;
            for (const FBox &Box : Boxes)
                Sum += Box.GetSize().X * Box.GetSize().Y;
            return Sum;
        };
        for (const float Yaw : {0.f, 90.f, 45.f, 10.f})
        {
            TArray<FBox> Boxes;
            for (int32 Index = 0; Index < 400; ++Index)
            {
                const FRotator Turn(0., Yaw, 0.);
                AddFootprint(Boxes, Size, FTransform(Turn, Turn.RotateVector(FVector(Index % 20 * 800., Index / 20 * 800., 0.))));
            }
            const int32 Before = Boxes.Num();
            JoinBoxes(Boxes);
            const double Share = Area(Boxes) / (16000. * 16000.);
            Check(FMath::Abs(Share - 1.) < 0.02 && (Yaw == 0.f || Yaw == 90.f ? Boxes.Num() == 1 : Boxes.Num() < 400), FString::Printf(TEXT("a floor of 400 turned %.0f degrees: %d boxes joined into %d, covering %.3f of it"), Yaw, Before, Boxes.Num(), Share));
        }
        // A real foundation and a machine, then neither.
        UWorld *World = Mod->GetWorld();
        const FVector Place(1234., 5678., 60000.);
        const auto Covered = [&](const FVector &Where) {
            return BoxesWithoutGrass(World).ContainsByPredicate([&](const FBox &Box) { return Box.IsInside(Where); });
        };
        UClass *MachineClass = LoadClass<AFGBuildable>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/ConstructorMk1/Build_ConstructorMk1.Build_ConstructorMk1_C"));
        auto *Machine = AFGBuildableSubsystem::Get(World)->BeginSpawnBuildable(MachineClass, FTransform(Place));
        Machine->FinishSpawning(FTransform(Place));
        const bool bMachine = Covered(Place + FVector(0., 0., -50.)), bBeside = Covered(Place + FVector(3000., 0., 0.));
        Machine->Destroy();
        Check(bMachine && !bBeside && !Covered(Place), FString::Printf(TEXT("grass under a machine kept away %d, beside it %d, dismantled %d"), bMachine, bBeside, Covered(Place)));
        auto *Light = AFGLightweightBuildableSubsystem::Get(World);
        UClass *FloorClass = LoadClass<AFGBuildable>(nullptr, TEXT("/Game/FactoryGame/Buildable/Building/Foundation/Build_Foundation_8x1_01.Build_Foundation_8x1_01_C"));
        FFactoryCustomizationData Paint;
        FRuntimeBuildableInstanceData Piece(FTransform(Place), Paint, Foundation(), nullptr);
        const int32 Index = Light && FloorClass ? Light->AddFromBuildableInstanceData(FloorClass, Piece) : INDEX_NONE;
        const bool bFloor = Covered(Place);
        if (Index != INDEX_NONE)
            Light->RemoveByInstanceIndex(FloorClass, Index);
        Check(bFloor && !Covered(Place), FString::Printf(TEXT("grass under a foundation kept away %d, dismantled %d"), bFloor, Covered(Place)));
        Plants(Mod, FloorClass, Paint);
        const double Start = FPlatformTime::Seconds();
        Mod->UpdateGrass();
        const int32 Boxes = Mod->GrassBoxes.Num();
        Mod->ClearGrass();
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST %d boxes without grass in %.1f ms"), Boxes, (FPlatformTime::Seconds() - Start) * 1000.);
    }

    static void Run(AHypertweaksSubsystem *Mod)
    {
        UWorld *World = Mod->GetWorld();
        FString Start;
        for (float Value : CurrentSettings)
            Start += FString::Printf(TEXT(" %.0f"), Value);
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST start, settings:%s, slots added: %d"), *Start, Mod->bSlotsAdded);
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST nodes as loaded: %s"), *Purities(World));
        UClass *Plate = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate.Desc_IronPlate_C"));
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST iron plate stack as loaded: %d"), UFGItemDescriptor::GetStackSize(Plate));
        // The last run left the time locked at 21:00: saved and loaded, it must still stand there 20 seconds on.
        static bool bLeftLocked = false;
        if (auto *Time = AFGTimeOfDaySubsystem::Get(World))
        {
            const float Loaded = Time->GetDaySeconds();
            Time->Tick(1.f);
            const float After = Time->GetDaySeconds();
            Check(bLeftLocked ? Mod->bTimeLocked && After == Loaded && FMath::Abs(Loaded - 21.f * 3600.f) < 60.f : !Mod->bTimeLocked && After > Loaded,
                  FString::Printf(TEXT("time as loaded: %.1f s past 21:00, locked %d, a second later %.1f s on"), Loaded - 21.f * 3600.f, Mod->bTimeLocked, After - Loaded));
        }
        const FString Loaded = Sky(Mod);
        Check(Weathers(World) == 1 && (bLeftLocked ? Loaded == TEXT("BP_Weather_Rain_Medium_C held") : !Loaded.EndsWith(TEXT("held"))),
              FString::Printf(TEXT("weather as loaded: %s, %d in the world"), *Loaded, Weathers(World)));
        int32 Growing = 0, Early = 0;
        for (TActorIterator<AFGItemPickup> It(World); It; ++It)
            if (const int32 Own = It->GetClass()->GetDefaultObject<AFGItemPickup>()->GetRespawnTimeInDays(); Own > 0)
            {
                ++Growing;
                Early += It->GetRespawnTimeInDays() != FMath::Max(FMath::RoundToInt32(Own * CurrentSettings[Regrowth] / 100.f), 1);
            }
        Check(Growing > 0 && Early == 0, FString::Printf(TEXT("plants as loaded: %d that grow back, %d not at the setting's %.0f%%"), Growing, Early, CurrentSettings[Regrowth]));
        for (int32 Index = 0; Index < SettingCount; ++Index)
            CurrentSettings[Index] = SettingInfo[Index].Default;
        Mod->SetWeather(EHypertweaksWeather::Auto);
        Mod->LockTime(false);
        Mod->Apply();

        // Nodes and miners
        const FString Map = Purities(World);
        AFGResourceNode *Ore = nullptr;
        for (TActorIterator<AFGResourceNode> It(World); It && !Ore; ++It)
            if (!It->IsA<AFGResourceDeposit>() && It->GetResourcePurity() == RP_Inpure && It->CanPlaceResourceExtractor() && It->GetResourceForm() == EResourceForm::RF_SOLID)
                Ore = *It;
        UClass *MinerClass = LoadClass<AFGBuildable>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/MinerMK1/Build_MinerMk1.Build_MinerMk1_C"));
        Check(Ore && MinerClass, TEXT("found an impure ore node and the miner"));
        if (Ore && MinerClass)
        {
            auto *Miner = Cast<AFGBuildableResourceExtractor>(AFGBuildableSubsystem::Get(World)->BeginSpawnBuildable(MinerClass, Ore->GetActorTransform()));
            Miner->SetResourceNode(Ore);
            Miner->FinishSpawning(Ore->GetActorTransform());
            const float Before = Miner->GetProductionCycleTime();
            Set(Mod, NodePurity, 3.f);
            const float Pure = Miner->GetProductionCycleTime();
            Check(FMath::IsNearlyEqual(Before, Pure * 4.f, 0.01f), FString::Printf(TEXT("running miner 4x faster on a pure node: cycle %.3f to %.3f s"), Before, Pure));
            Check(Purities(World).StartsWith(TEXT("0 impure, 0 normal")), TEXT("all pure: ") + Purities(World));
            Set(Mod, NodePurity, 1.f);
            Check(Purities(World).EndsWith(TEXT(" 0 normal, 0 pure")), TEXT("all impure: ") + Purities(World));
            Set(Mod, NodePurity, 0.f);
            Check(Purities(World) == Map && Miner->GetProductionCycleTime() == Before, TEXT("back to the map's: ") + Purities(World));
            Miner->Destroy();
        }

        // Player: slots, stacks, falls and healing
        UClass *PlayerClass = LoadClass<AFGCharacterPlayer>(nullptr, TEXT("/Game/FactoryGame/Character/Player/Char_Player.Char_Player_C"));
        FActorSpawnParameters Always;
        Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto *Player = PlayerClass ? World->SpawnActor<AFGCharacterPlayer>(PlayerClass, FTransform(FVector(0., 0., 50000.)), Always) : nullptr;
        Check(Player != nullptr, TEXT("spawned a player"));
        if (Player)
        {
            UFGInventoryComponent *Bag = Player->GetInventory();
            const int32 Slots = Bag->GetSizeLinear();
            Set(Mod, InventorySlots, 50.f);
            Check(Bag->GetSizeLinear() == Slots + 50, FString::Printf(TEXT("50 more slots: %d to %d"), Slots, Bag->GetSizeLinear()));
            // After a load the game counts unlocks from bought milestones again, so this one may add nothing the second time.
            const int32 UnlockedBefore = AFGUnlockSubsystem::Get(World)->GetNumTotalInventorySlots();
            AFGUnlockSubsystem::Get(World)->UnlockInventorySlots(5);
            const int32 More = AFGUnlockSubsystem::Get(World)->GetNumTotalInventorySlots() - UnlockedBefore;
            Check(Bag->GetSizeLinear() == Slots + 50 + More, FString::Printf(TEXT("%d unlocked on top: %d"), More, Bag->GetSizeLinear()));
            auto *Second = World->SpawnActor<AFGCharacterPlayer>(PlayerClass, FTransform(FVector(0., 0., 60000.)), Always);
            Check(Second->GetInventory()->GetSizeLinear() == Slots + 50 + More, FString::Printf(TEXT("a player joining later has them too: %d"), Second->GetInventory()->GetSizeLinear()));
            Second->Destroy();
            const int32 Had = Bag->GetNumItems(Plate); // the starting items
            Bag->AddStackToIndex(Slots + 20, FInventoryStack(7, Plate));
            Set(Mod, InventorySlots, 0.f);
            Check(Bag->GetSizeLinear() == Slots + 21 && Bag->GetNumItems(Plate) == Had + 7 && Mod->bSlotsAdded, FString::Printf(TEXT("off with an item in an extra slot keeps it: %d slots, %d plates"), Bag->GetSizeLinear(), Bag->GetNumItems(Plate)));
            Bag->Empty();
            Mod->Apply();
            Check(Bag->GetSizeLinear() == Slots + More && !Mod->bSlotsAdded, FString::Printf(TEXT("emptied, the extra slots go: %d"), Bag->GetSizeLinear()));

            const int32 Vanilla = UFGItemDescriptor::GetStackSize(Plate);
            Bag->AddStack(FInventoryStack(Vanilla, Plate), true);
            Set(Mod, StackMultiplier, 10.f);
            Check(Bag->GetSlotSize(0, Plate) == Vanilla * 10, FString::Printf(TEXT("stack of plates %d to %d"), Vanilla, Bag->GetSlotSize(0, Plate)));
            Bag->AddStack(FInventoryStack(Vanilla * 9, Plate), true);
            FInventoryStack First;
            Bag->GetStackFromIndex(0, First);
            Check(First.NumItems == Vanilla * 10 && Bag->IsIndexEmpty(1), FString::Printf(TEXT("a part-full slot fills up: %d"), First.NumItems));
            Set(Mod, StackMultiplier, 1.f);
            Check(Bag->GetSlotSize(0, Plate) == Vanilla && Bag->GetNumItems(Plate) == Vanilla * 10, FString::Printf(TEXT("off keeps the overfull slot: %d plates, size %d"), Bag->GetNumItems(Plate), Bag->GetSlotSize(0, Plate)));
            const int32 Added = Bag->AddStack(FInventoryStack(50, Plate), true);
            Check(Added == 50 && Bag->GetNumItems(Plate) == Vanilla * 10 + 50, FString::Printf(TEXT("adding 50 beside it: %d added, %d plates"), Added, Bag->GetNumItems(Plate)));
            const int32 BeforeSort = Bag->GetNumItems(Plate);
            Bag->SortInventory();
            Check(Bag->GetNumItems(Plate) == BeforeSort, FString::Printf(TEXT("sorting an overfull inventory: %d plates"), Bag->GetNumItems(Plate)));
            Bag->Empty();

            int32 Equipment = 0, Fluids = 0;
            Set(Mod, StackMultiplier, 100.f);
            TArray<UClass *> Items;
            GetDerivedClasses(UFGItemDescriptor::StaticClass(), Items);
            int32 Largest = 0;
            for (UClass *Item : Items)
            {
                const int32 Size = UFGItemDescriptor::GetStackSize(Item);
                if (UFGItemDescriptor::GetForm(Item) != EResourceForm::RF_SOLID)
                    ++Fluids;
                else if (Size == 1)
                    ++Equipment;
                else
                    Largest = FMath::Max(Largest, Size);
            }
            Check(Largest == 50000, FString::Printf(TEXT("largest stack at 100x is %d; %d one-per-slot and %d non-solid items left alone, of %d"), Largest, Equipment, Fluids, Items.Num()));
            Set(Mod, StackMultiplier, 1.f);

            const int32 Fall = Player->CalculateFallDamage(-4000.f);
            CurrentSettings[FallDamage] = 50.f;
            const int32 Half = Player->CalculateFallDamage(-4000.f);
            CurrentSettings[FallDamage] = 0.f;
            Check(Fall > 1 && FMath::Abs(Half * 2 - Fall) <= 1 && Player->CalculateFallDamage(-4000.f) == 0, FString::Printf(TEXT("fall damage %d, at 50%% %d, at 0%% %d"), Fall, Half, Player->CalculateFallDamage(-4000.f)));
            CurrentSettings[FallDamage] = 100.f;

            UFGHealthComponent *Health = Player->GetHealthComponent();
            const float Full = Health->GetMaxHealth();
            auto Hurt = [&](float To) {
                Health->ResetHealth();
                Health->TakeDamage(Player, Full - To, GetDefault<UDamageType>(), nullptr, nullptr);
            };
            Hurt(10.f);
            UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST hurt to %.1f of %.0f"), Health->GetCurrentHealth(), Full);
            FHypertweaksAccess::ForgetDamage(Player);
            UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST healing curve:%s"), *FHypertweaksAccess::HealingCurve(Player));
            const float Normal = Heal(Player, 0.1f);
            CurrentSettings[RegenSpeed] = 500.f;
            const float Fast = Heal(Player, 0.1f);
            Check(Normal > 0.f && FMath::IsNearlyEqual(Fast, Normal * 5.f, Normal), FString::Printf(TEXT("healing per 0.1 s %.3f, at 500%% %.3f"), Normal, Fast));
            CurrentSettings[RegenSpeed] = 100.f;
            Hurt(Full - 20.f);
            FHypertweaksAccess::ForgetDamage(Player);
            const float Slow = Heal(Player, 0.1f);
            CurrentSettings[RegenSlowdown] = 50.f;
            const float Half50 = Heal(Player, 0.1f);
            CurrentSettings[RegenSlowdown] = 0.f;
            const float Constant = Heal(Player, 0.1f);
            for (int32 Tick = 0; Tick < 200; ++Tick)
                Heal(Player, 0.1f);
            Check(Constant > Half50 && Half50 > Slow && Health->GetCurrentHealth() == Full,
                  FString::Printf(TEXT("at 80 health the game heals %.3f, slowdown 50%% %.3f, 0%% %.3f, after 20 s %.1f of %.0f"), Slow, Half50, Constant, Health->GetCurrentHealth(), Full));
            Hurt(Full - 20.f);
            FHypertweaksAccess::JustHurt(Player);
            const float Waiting = Heal(Player, 0.1f);
            CurrentSettings[RegenWait] = 0.f;
            const float NoWait = Heal(Player, 0.1f);
            Check(Waiting == 0.f && NoWait > 0.f, FString::Printf(TEXT("just hurt: heals %.3f, with no wait %.3f"), Waiting, NoWait));
            CurrentSettings[RegenSlowdown] = CurrentSettings[RegenWait] = 100.f;

            // The game adds how far the camera is behind the player, which the setting leaves alone.
            const float OwnReach = Player->GetUseDistance(), Arm = FHypertweaksAccess::ReachWithoutCamera(Player);
            Set(Mod, Reach, 300.f);
            const float Far3 = Player->GetUseDistance();
            Set(Mod, Reach, 100.f);
            Check(Arm > 0.f && FMath::IsNearlyEqual(Far3, OwnReach + Arm * 2.f, 1.f) && Player->GetUseDistance() == OwnReach, FString::Printf(TEXT("reach %.0f cm (%.0f without the camera), at 300%% %.0f, off again %.0f"), OwnReach, Arm, Far3, Player->GetUseDistance()));

            const float Rays = FHypertweaksAccess::Radiate(Player);
            Set(Mod, RadiationDamage, 50.f);
            const float HalfRays = FHypertweaksAccess::Radiate(Player);
            Set(Mod, RadiationDamage, 0.f);
            const float NoRays = FHypertweaksAccess::Radiate(Player);
            Set(Mod, RadiationDamage, 100.f);
            Check(Rays > 0.f && FMath::IsNearlyEqual(HalfRays, Rays / 2.f, Rays * 0.01f) && NoRays == 0.f, FString::Printf(TEXT("radiation takes %.1f health, at 50%% %.1f, at 0%% %.1f"), Rays, HalfRays, NoRays));
            Health->ResetHealth();

            // A plant that takes more than a day, picked by the player
            auto *Clock = AFGTimeOfDaySubsystem::Get(World);
            auto Plant = [&]() -> AFGItemPickup * {
                for (TActorIterator<AFGItemPickup> It(World); It; ++It)
                    if (!It->IsPickedUp() && !It->GetDestroyOnPickup() && It->GetItemState() == FGEItemState::ES_NORMAL && It->GetRespawnTimeInDays() > 1)
                        return *It;
                return nullptr;
            };
            const float Hour = Clock->GetDaySeconds();
            for (const float Setting : {100.f, 0.f})
            {
                Set(Mod, Regrowth, 100.f);
                AFGItemPickup *Picked = Plant();
                Check(Picked != nullptr, TEXT("found a plant that grows back"));
                if (!Picked)
                    break;
                const FIntPoint OwnDays = FHypertweaksAccess::GrowDays(Picked);
                Set(Mod, Regrowth, Setting);
                const FIntPoint SetDays = FHypertweaksAccess::GrowDays(Picked);
                Picked->PickUpByCharacter(Player);
                const bool bPicked = Picked->IsPickedUp();
                Picked->Grow();
                const bool bSameDay = !Picked->IsPickedUp(), bPassed = PassDay(Clock);
                Picked->Grow();
                Check(bPicked && !bSameDay && bPassed && !Picked->IsPickedUp() == (Setting == 0.f),
                      FString::Printf(TEXT("%s at %.0f%%: %d days instead of %d; picked %d, back the same day %d, the next day %d"), *Picked->GetClass()->GetName(), Setting, SetDays.X, OwnDays.X, bPicked,
                                      bSameDay, !Picked->IsPickedUp()));
                Set(Mod, Regrowth, 100.f);
                Check(FHypertweaksAccess::GrowDays(Picked) == OwnDays, TEXT("back to the plant's own days"));
            }
            Clock->SetDaySeconds(Hour);
            Bag->Empty();

            // Speeds, each with its own setting, and with Blade Runners on
            UFGCharacterMovementComponent *Movement = Player->GetFGMovementComponent();
            auto Speeds = [&] {
                return TArray<float>{Movement->MaxWalkSpeed, Movement->mMaxSprintSpeed, FMath::Square(Movement->GetMaxJumpZVelocity()), Movement->mClimbSpeed,
                                     FHypertweaksAccess::Zipline(Movement), Movement->MaxFlySpeed, FHypertweaksAccess::FlySprint(Movement)};
            };
            const TArray<float> OwnSpeeds = Speeds();
            const ESetting SpeedSettings[] = {MoveSpeed, MoveSpeed, JumpHeight, LadderSpeed, ZiplineSpeed, FlySpeed, FlySpeed};
            const TCHAR *SpeedNames[] = {TEXT("walk"), TEXT("sprint"), TEXT("jump (speed squared)"), TEXT("ladder"), TEXT("zipline"), TEXT("fly"), TEXT("fly sprint")};
            for (ESetting Setting : {MoveSpeed, JumpHeight, LadderSpeed, ZiplineSpeed, FlySpeed})
            {
                Set(Mod, Setting, 300.f);
                Mod->Apply();
                const TArray<float> Now = Speeds();
                bool bOnlyThese = true;
                FString Changed;
                for (int32 Index = 0; Index < Now.Num(); ++Index)
                {
                    const float Want = OwnSpeeds[Index] * (SpeedSettings[Index] == Setting ? 3.f : 1.f);
                    bOnlyThese &= OwnSpeeds[Index] > 0.f && FMath::IsNearlyEqual(Now[Index], Want, Want * 0.001f);
                    if (SpeedSettings[Index] == Setting)
                        Changed += FString::Printf(TEXT(" %s %.0f to %.0f"), SpeedNames[Index], OwnSpeeds[Index], Now[Index]);
                }
                Check(bOnlyThese, FString::Printf(TEXT("%s at 300%% changes only:%s"), SettingInfo[Setting].Key + 12, *Changed));
                Set(Mod, Setting, 100.f);
            }
            for (float Height : {100.f, 200.f, 300.f, 500.f})
                UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST landing a %.0f%% jump: %d damage, with Blade Runners' 1.5x speed %d"), Height,
                       Player->CalculateFallDamage(-Movement->JumpZVelocity * FMath::Sqrt(Height / 100.f)),
                       Player->CalculateFallDamage(-1.5f * Movement->JumpZVelocity * FMath::Sqrt(Height / 100.f)));
            // Hypertubes
            const FPlayerPipeHyperData &Tube = Movement->GetPipeHyperDataRef();
            const auto Tubes = [&] { return TArray<float>{Tube.mMinPipeSpeed, Tube.mPipeConstantAcceleration, Tube.mPipeGravityStrength, Tube.mPipeFriction, Tube.mPipeCurveDamping}; };
            const TArray<float> OwnTubes = Tubes();
            const ESetting TubeSettings[] = {TubeSpeed, TubeAcceleration, TubeGravity, TubeFriction, TubeBends};
            const float TubeValues[] = {300.f, 200.f, 50.f, 0.f, 0.f};
            for (int32 Setting = 0; Setting < 5; ++Setting)
            {
                Set(Mod, TubeSettings[Setting], TubeValues[Setting]);
                Mod->Apply();
                const TArray<float> Now = Tubes();
                bool bOnlyThis = true;
                for (int32 Index = 0; Index < 5; ++Index)
                    bOnlyThis &= OwnTubes[Index] > 0.f && FMath::IsNearlyEqual(Now[Index], OwnTubes[Index] * (Index == Setting ? TubeValues[Setting] / 100.f : 1.f), OwnTubes[Index] * 0.001f);
                Check(bOnlyThis, FString::Printf(TEXT("%s at %.0f%% changes only: %.2f to %.2f"), SettingInfo[TubeSettings[Setting]].Key + 12, TubeValues[Setting], OwnTubes[Setting], Now[Setting]));
                Set(Mod, TubeSettings[Setting], 100.f);
            }
            Check(Tubes() == OwnTubes, TEXT("hypertubes back to the game's"));
            const auto InTube = [&](float Setting) {
                CurrentSettings[TubeExit] = Setting;
                Movement->SetMovementMode(MOVE_Custom, uint8(ECustomMovementMode::CMM_PipeHyper));
                const bool bIn = Movement->IsInHyperPipe();
                FHypertweaksAccess::LeaveTube(Player);
                CurrentSettings[TubeExit] = 0.f;
                return FIntPoint(bIn, Movement->IsInHyperPipe());
            };
            const FIntPoint Stay = InTube(0.f), Leave = InTube(1.f);
            Check(Stay == FIntPoint(1, 1) && Leave == FIntPoint(1, 0) && Movement->MovementMode == MOVE_Falling, FString::Printf(TEXT("the leave key: off, still in the tube %d; on, %d"), Stay.Y, Leave.Y));

            auto *Pack = SpawnEquipment<AFGHoverPack>(World, Player);
            Check(Pack != nullptr, TEXT("spawned a hoverpack"));
            if (Pack)
            {
                const float Hover = Pack->GetHoverSpeed(false), Accelerate = Pack->GetHoverAccelerationSpeed(false);
                CurrentSettings[FlySpeed] = 200.f;
                Pack->Tick(0.01f);
                Check(Hover > 0.f && Pack->GetHoverSpeed(false) == Hover * 2.f && Pack->GetHoverAccelerationSpeed(false) == Accelerate * 2.f,
                      FString::Printf(TEXT("hoverpack %.0f to %.0f"), Hover, Pack->GetHoverSpeed(false)));
                CurrentSettings[FlySpeed] = 100.f;
                const FVector Extras = FHypertweaksAccess::HoverExtras(Pack);
                CurrentSettings[HoverSprint] = 200.f;
                CurrentSettings[HoverBraking] = 150.f;
                CurrentSettings[HoverRange] = 500.f;
                CurrentSettings[HoverAcceleration] = 300.f;
                Pack->Tick(0.01f);
                const FVector More = FHypertweaksAccess::HoverExtras(Pack);
                Check(Extras.GetMin() > 0. && More.Equals(Extras * FVector(2., 1.5, 5.), 0.01) && FMath::IsNearlyEqual(Pack->GetHoverAccelerationSpeed(false), Accelerate * 3.f, 1.f) && Pack->GetHoverSpeed(false) == Hover,
                      FString::Printf(TEXT("hoverpack sprint, braking and range %s to %s, acceleration %.0f to %.0f"), *Extras.ToString(), *More.ToString(), Accelerate, Pack->GetHoverAccelerationSpeed(false)));
                for (const ESetting Setting : {HoverSprint, HoverBraking, HoverRange, HoverAcceleration})
                    CurrentSettings[Setting] = 100.f;
                Pack->Tick(0.01f);
                Check(Pack->GetHoverSpeed(false) == Hover && FHypertweaksAccess::HoverExtras(Pack) == Extras, TEXT("hoverpack back to the game's"));
                Pack->Destroy();
            }
            auto *Stilts = SpawnEquipment<AFGJumpingStilts>(World, Player);
            Check(Stilts != nullptr, TEXT("spawned Blade Runners"));
            const float Sprint = Movement->mMaxSprintSpeed;
            float Worn = 0.f;
            if (Stilts)
            {
                Stilts->Equip(Player);
                Worn = FHypertweaksAccess::SprintSpeed(Movement);
                Stilts->UnEquip();
            }
            Set(Mod, MoveSpeed, 200.f);
            if (Stilts)
            {
                Stilts->Equip(Player);
                const float Worn2 = FHypertweaksAccess::SprintSpeed(Movement);
                Stilts->UnEquip();
                Check(Worn > Sprint && FMath::IsNearlyEqual(Worn2, Worn * 2.f, 1.f) && Movement->mMaxSprintSpeed == Sprint * 2.f,
                      FString::Printf(TEXT("Blade Runners sprint %.0f, at 200%% %.0f, taken off %.0f"), Worn, Worn2, Movement->mMaxSprintSpeed));
                Stilts->Equip(Player);
                Set(Mod, MoveSpeed, 100.f);
                Check(FMath::IsNearlyEqual(FHypertweaksAccess::SprintSpeed(Movement), Worn, 1.f), FString::Printf(TEXT("off while wearing them: %.0f"), FHypertweaksAccess::SprintSpeed(Movement)));
                Stilts->UnEquip();
                Stilts->Destroy();
            }
            Set(Mod, MoveSpeed, 100.f);
            bool bBack = true;
            const TArray<float> Final = Speeds();
            for (int32 Index = 0; Index < Final.Num(); ++Index)
                bBack &= FMath::IsNearlyEqual(Final[Index], OwnSpeeds[Index], OwnSpeeds[Index] * 0.001f);
            Check(bBack, TEXT("every speed back to the game's"));

            auto *Saw = SpawnEquipment<AFGChainsaw>(World, Player);
            Check(Saw != nullptr, TEXT("spawned a chainsaw"));
            if (Saw)
            {
                const float Radius = FHypertweaksAccess::Radius(Saw), Cut = FHypertweaksAccess::CutTime(Saw);
                CurrentSettings[SawRadius] = 300.f;
                CurrentSettings[SawTime] = 50.f;
                Saw->Tick(0.01f);
                Check(Radius > 0.f && FHypertweaksAccess::Radius(Saw) == Radius * 3.f && FHypertweaksAccess::CutTime(Saw) == Cut / 2.f,
                      FString::Printf(TEXT("chainsaw radius %.0f to %.0f cm, cut %.2f to %.2f s"), Radius, FHypertweaksAccess::Radius(Saw), Cut, FHypertweaksAccess::CutTime(Saw)));
                CurrentSettings[SawTime] = 0.f;
                Saw->Tick(0.01f);
                Check(FHypertweaksAccess::CutTime(Saw) > 0.f, FString::Printf(TEXT("cut time at 0%% %.2f s"), FHypertweaksAccess::CutTime(Saw)));
                // Fuel: what it burns with these in the bag, or nothing
                auto Burns = [&](float Setting, TArray<const TCHAR *> Paths) {
                    CurrentSettings[SawFuel] = Setting;
                    Bag->Empty();
                    TArray<UClass *> Items;
                    for (const TCHAR *Path : Paths)
                    {
                        Items.Add(LoadClass<UFGItemDescriptor>(nullptr, Path));
                        Check(Items.Last() && Bag->AddStack(FInventoryStack(5, Items.Last()), true) == 5, FString::Printf(TEXT("carrying %s"), Path));
                    }
                    Saw->Tick(0.01f);
                    const bool bBurns = FHypertweaksAccess::BurnsFuel(Saw);
                    FString Used = bBurns ? TEXT("?") : TEXT("nothing");
                    for (UClass *Item : Items)
                        if (Item && Bag->GetNumItems(Item) == 4)
                            Used = Item->GetName();
                    Bag->Empty();
                    CurrentSettings[SawFuel] = 0.f;
                    return Used;
                };
                const TCHAR *Biofuel = TEXT("/Game/FactoryGame/Resource/Parts/BioFuel/Desc_Biofuel.Desc_Biofuel_C");
                const TCHAR *Coal = TEXT("/Game/FactoryGame/Resource/RawResources/Coal/Desc_Coal.Desc_Coal_C");
                const TCHAR *Wood = TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Wood.Desc_Wood_C");
                const TCHAR *Packaged = TEXT("/Game/FactoryGame/Resource/Parts/Fuel/Desc_Fuel.Desc_Fuel_C");
                const TCHAR *Iron = TEXT("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate.Desc_IronPlate_C");
                const TCHAR *Rod = TEXT("/Game/FactoryGame/Resource/Parts/NuclearFuelRod/Desc_NuclearFuelRod.Desc_NuclearFuelRod_C");
                const FString Fuels[] = {Burns(0.f, {Biofuel}), Burns(0.f, {Coal}), Burns(1.f, {Coal}), Burns(1.f, {Packaged}), Burns(1.f, {Coal, Wood}), Burns(1.f, {Coal, Biofuel}), Burns(1.f, {Iron, Rod})};
                Check(Fuels[0] == TEXT("Desc_Biofuel_C") && Fuels[1] == TEXT("nothing"), FString::Printf(TEXT("any fuel off: from biofuel it burns %s, from coal %s"), *Fuels[0], *Fuels[1]));
                Check(Fuels[2] == TEXT("Desc_Coal_C") && Fuels[3] == TEXT("Desc_Fuel_C"), FString::Printf(TEXT("any fuel on: from coal %s, from packaged fuel %s"), *Fuels[2], *Fuels[3]));
                Check(Fuels[4] == TEXT("Desc_Wood_C") && Fuels[5] == TEXT("Desc_Biofuel_C") && Fuels[6] == TEXT("nothing"),
                      FString::Printf(TEXT("from coal and wood %s, from coal and biofuel %s, from iron plates and a fuel rod %s"), *Fuels[4], *Fuels[5], *Fuels[6]));
                CurrentSettings[SawRadius] = CurrentSettings[SawTime] = 100.f;
                Saw->Tick(0.01f);
                Check(FHypertweaksAccess::Radius(Saw) == Radius && FHypertweaksAccess::CutTime(Saw) == Cut, TEXT("chainsaw back to the game's"));
                Saw->Destroy();
            }

            auto *Gun = Player->GetBuildGun();
            auto *Dismantle = Gun ? Cast<UFGBuildGunStateDismantle>(Gun->GetBuildGunStateFor(EBuildGunState::BGS_DISMANTLE)) : nullptr;
            Check(Dismantle != nullptr, TEXT("found the dismantle tool"));
            if (Dismantle)
            {
                auto Limit = [&](float Setting) {
                    CurrentSettings[DismantleLimit] = Setting;
                    Dismantle->OnBuildGunModeChanged(Dismantle->GetInitialBuildGunMode()); // what the build gun does when you press dismantle
                    return Dismantle->GetMaxNumPendingDismantleActors();
                };
                const int32 Own = Limit(0.f), Low = Limit(10.f), High = Limit(500.f), Back = Limit(0.f);
                Check(Own > 0 && Low == Own && High == 500 && Back == Own, FString::Printf(TEXT("mass dismantle %d, at 10 %d, at 500 %d, off again %d"), Own, Low, High, Back));
            }
            auto *Controller = World->SpawnActor<AFGPlayerController>(World->GetAuthGameMode()->PlayerControllerClass, Always);
            Check(Controller != nullptr, TEXT("spawned a player controller"));
            if (Controller)
            {
                const float OwnFactor = FHypertweaksAccess::RespawnFactor(Health);
                auto Back = [&](float Setting) {
                    CurrentSettings[RespawnHealth] = Setting;
                    FHypertweaksAccess::DieAndRespawn(Player, Controller);
                    CurrentSettings[RespawnHealth] = 0.f;
                    return Health->GetCurrentHealth();
                };
                const float OwnBack = Back(0.f), LowBack = Back(1.f), HighBack = Back(80.f), FullBack = Back(100.f);
                Check(OwnBack > 0.f && OwnBack < Full && LowBack == OwnBack && FMath::IsNearlyEqual(HighBack, Full * 0.8f, 0.1f) && FullBack == Full && FHypertweaksAccess::RespawnFactor(Health) == OwnFactor,
                      FString::Printf(TEXT("health after dying %.0f, at 1%% %.0f, at 80%% %.0f, at 100%% %.0f of %.0f; the saved value stays %.2f"), OwnBack, LowBack, HighBack, FullBack, Full, FHypertweaksAccess::RespawnFactor(Health)));
                Controller->UnPossess();
                Controller->Destroy();
            }
            Player->Destroy();
        }

        // Weather
        TActorIterator<AFGSkySphere> SkyActor(World);
        Check(bool(SkyActor), TEXT("found the sky"));
        if (SkyActor)
        {
            auto *Commands = AChatCommandSubsystem::Get(World);
            Check(Commands && Cast<AHypertweaksWeatherCommand>(Commands->FindCommandByName(TEXT("weather"))), TEXT("/weather is registered"));
            const TPair<const TCHAR *, const TCHAR *> Kinds[] = {{TEXT("clear"), TEXT("BP_Weather_Clear_C held")}, {TEXT("overcast"), TEXT("BP_Weather_Overcast_C held")},
                                                                {TEXT("rain"), TEXT("BP_Weather_Rain_Medium_C held")}, {TEXT("storm"), TEXT("BP_Weather_Thunderstorm_C held")}};
            for (const auto &[Text, Want] : Kinds)
            {
                const bool bTaken = Mod->WeatherCommand(Text);
                const AFGWeatherReaction *Now = SkyActor->CurrentWeatherReaction;
                SkyActor->mTimeUntilNextWeatherState = 0.f; // the game would change it now
                SkyActor->Tick(1.f);
                Mod->WeatherCommand(Text);
                Check(bTaken && Sky(Mod) == Want && SkyActor->CurrentWeatherReaction == Now, FString::Printf(TEXT("/weather %s: %s, still the same one after its time is up"), Text, *Sky(Mod)));
            }
            int32 TakenBad = 0;
            for (const TCHAR *Bad : {TEXT("snow"), TEXT("1"), TEXT(""), TEXT("EHypertweaksWeather_MAX"), TEXT("MAX")})
                TakenBad += Mod->WeatherCommand(Bad);
            Mod->SetWeather(EHypertweaksWeather(200));
            Check(TakenBad == 0 && Mod->Weather == EHypertweaksWeather::Storm, FString::Printf(TEXT("bad weathers change nothing, %d taken"), TakenBad));
            const AFGWeatherReaction *Held = SkyActor->CurrentWeatherReaction;
            Mod->WeatherCommand(TEXT("auto"));
            SkyActor->Tick(0.1f);
            Check(Mod->Weather == EHypertweaksWeather::Auto && !SkyActor->bLockWeatherState && SkyActor->CurrentWeatherReaction != Held && SkyActor->mTimeUntilNextWeatherState > 0.f,
                  FString::Printf(TEXT("/weather auto: the game picks %s for %.0f s"), *Sky(Mod), SkyActor->mTimeUntilNextWeatherState));
        }

        // HUB pod: milestones only
        UClass *Milestone = LoadClass<UFGSchematic>(nullptr, TEXT("/Game/FactoryGame/Schematics/Progression/Schematic_1-1.Schematic_1-1_C"));
        UClass *Research = LoadClass<UFGSchematic>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/Caterium_RS/Research_Caterium_0.Research_Caterium_0_C"));
        Check(Milestone && Research, TEXT("found a milestone and a MAM research"));
        if (Milestone && Research)
        {
            const float Pod = UFGSchematic::GetTimeToComplete(Milestone), Mam = UFGSchematic::GetTimeToComplete(Research);
            CurrentSettings[HubTime] = 25.f;
            Check(Pod > 0.f && UFGSchematic::GetTimeToComplete(Milestone) == Pod / 4.f && UFGSchematic::GetTimeToComplete(Research) == Mam,
                  FString::Printf(TEXT("pod away %.0f s, at 25%% %.0f s; MAM stays %.0f s"), Pod, UFGSchematic::GetTimeToComplete(Milestone), Mam));
            CurrentSettings[HubTime] = 100.f;
            CurrentSettings[ResearchTime] = 25.f;
            Check(Mam > 0.f && UFGSchematic::GetTimeToComplete(Research) == Mam / 4.f && UFGSchematic::GetTimeToComplete(Milestone) == Pod,
                  FString::Printf(TEXT("research %.0f s, at 25%% %.0f s; pod stays %.0f s"), Mam, UFGSchematic::GetTimeToComplete(Research), UFGSchematic::GetTimeToComplete(Milestone)));
            CurrentSettings[ResearchTime] = 0.f;
            TArray<UClass *> Schematics;
            GetDerivedClasses(UFGSchematic::StaticClass(), Schematics);
            int32 HardDrives = 0, Slow = 0;
            for (UClass *Schematic : Schematics)
                if (UFGSchematic::GetType(Schematic) == ESchematicType::EST_HardDrive)
                {
                    ++HardDrives;
                    Slow += UFGSchematic::GetTimeToComplete(Schematic) != 0.f;
                }
            Check(UFGSchematic::GetTimeToComplete(Research) == 0.f && Slow == 0, FString::Printf(TEXT("research at 0%% is instant, and %d hard drive ones, %d not"), HardDrives, Slow));
            CurrentSettings[ResearchTime] = 100.f;
        }

        // Day and night
        auto *Time = AFGTimeOfDaySubsystem::Get(World);
        Check(Time != nullptr, TEXT("found the time of day"));
        if (Time)
        {
            const float Day = Time->GetDayLength(), Night = Time->GetNightLength();
            Set(Mod, DayLength, 200.f);
            Set(Mod, NightLength, 50.f);
            Check(Day > 0.f && Night > 0.f && Time->GetDayLength() == Day * 2.f && Time->GetNightLength() == Night / 2.f,
                  FString::Printf(TEXT("day %.1f min, at 200%% %.1f; night %.1f, at 50%% %.1f"), Day, Time->GetDayLength(), Night, Time->GetNightLength()));
            Set(Mod, NightLength, 0.f);
            const float None = Time->GetNightLength(), Was = Time->GetDaySeconds();
            const int32 Days = Time->GetPassedDays();
            Time->SetDaySeconds(23.f * 3600.f);
            int32 Frames = 0;
            while (Time->IsNight() && ++Frames < 1000)
                Time->Tick(0.033f);
            Check(None > 0.f && Frames > 0 && Frames < 1000 && Time->GetPassedDays() == Days + 1, FString::Printf(TEXT("night at 0%%: from 23:00 to morning in %.1f s, %d day passed"), Frames * 0.033f, Time->GetPassedDays() - Days));
            Time->SetDaySeconds(Was);
            Set(Mod, DayLength, 100.f);
            Set(Mod, NightLength, 100.f);
            Check(Time->GetDayLength() == Day && Time->GetNightLength() == Night, TEXT("day and night back to the game's"));

            // /time
            auto *Commands = AChatCommandSubsystem::Get(World);
            Check(Commands && Cast<AHypertweaksTimeCommand>(Commands->FindCommandByName(TEXT("time"))), TEXT("/time is registered"));
            const auto At = [&](const TCHAR *Text) { return Mod->TimeCommand(Text) ? Time->GetTimeOfDayHours() : -1.f; };
            const float Noon = At(TEXT("12:00")), Seven = At(TEXT("7")), Half = At(TEXT("19:30"));
            Check(Noon == 12.f && Seven == 7.f && Half == 19.5f, FString::Printf(TEXT("/time 12:00, 7 and 19:30 set %.2f, %.2f and %.2f"), Noon, Seven, Half));
            int32 Taken = 0;
            for (const TCHAR *Bad : {TEXT("24:00"), TEXT("12:60"), TEXT("-1"), TEXT("noon"), TEXT("12:"), TEXT(":30"), TEXT("1:2:3"), TEXT("")})
                Taken += Mod->TimeCommand(Bad);
            Mod->SetTime(NAN);
            Check(Taken == 0 && Time->GetTimeOfDayHours() == 19.5f, FString::Printf(TEXT("bad times leave the clock alone, %d taken"), Taken));
            Time->Tick(1.f);
            const float Running = Time->GetTimeOfDayHours();
            Mod->TimeCommand(TEXT("lock"));
            Time->Tick(1.f);
            const float Locked = Time->GetTimeOfDayHours(), Moved = At(TEXT("21:00"));
            Time->Tick(1.f);
            const bool bStill = Mod->bTimeLocked && Time->GetTimeOfDayHours() == Moved;
            Mod->TimeCommand(TEXT("unlock"));
            Time->Tick(1.f);
            Check(Running > 19.5f && Locked == Running && Moved == 21.f && bStill && !Mod->bTimeLocked && Time->GetTimeOfDayHours() > Moved,
                  FString::Printf(TEXT("time runs to %.4f, stays there locked (%.4f), can be set to %.2f while locked, and runs on unlocked (%.4f)"), Running, Locked, Moved, Time->GetTimeOfDayHours()));
        }

        // Craft bench
        UClass *BenchClass = LoadClass<AFGBuildable>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/WorkBench/Build_WorkBench.Build_WorkBench_C"));
        UClass *PlateRecipe = LoadClass<UFGRecipe>(nullptr, TEXT("/Game/FactoryGame/Recipes/Constructor/Recipe_IronPlate.Recipe_IronPlate_C"));
        UFGInventoryComponent *Materials = NewObject<UFGInventoryComponent>(Mod);
        Materials->RegisterComponent();
        Materials->Resize(10);
        AFGBuildable *BenchActor = BenchClass ? AFGBuildableSubsystem::Get(World)->BeginSpawnBuildable(BenchClass, FTransform(FVector(0., 0., 50000.))) : nullptr;
        if (BenchActor)
            BenchActor->FinishSpawning(FTransform(FVector(0., 0., 50000.)));
        auto *Bench = BenchActor ? BenchActor->FindComponentByClass<UFGWorkBench>() : nullptr;
        Check(Bench && PlateRecipe, TEXT("found the craft bench and iron plates"));
        if (Bench && PlateRecipe)
        {
            for (const FItemAmount &Item : PlateRecipe->GetDefaultObject<UFGRecipe>()->GetIngredients())
                Materials->AddStack(FInventoryStack(Item.Amount * 5, Item.ItemClass), true);
            Bench->SetInventory(Materials);
            auto Progress = [&](float Setting) {
                CurrentSettings[CraftSpeed] = Setting;
                Bench->SetRecipe(PlateRecipe); // starts from nothing
                Bench->Produce(0.01f);
                CurrentSettings[CraftSpeed] = 100.f;
                return Bench->GetManufacturingProgress();
            };
            const float Normal = Progress(100.f), Fast = Progress(500.f);
            Check(Normal > 0.f && FMath::IsNearlyEqual(Fast, Normal * 5.f, Normal * 0.01f), FString::Printf(TEXT("crafting per 0.01 s %.4f, at 500%% %.4f"), Normal, Fast));
        }
        if (BenchActor)
            BenchActor->Destroy();

        // Belts and pipes without poles and supports, each with its own setting
        Supports<AFGConveyorBeltHologram>(Mod, TEXT("Recipe_ConveyorBeltMk1"), TEXT("Recipe_ConveyorPole"), NoPoles, NoPipeSupports);
        Supports<AFGPipelineHologram>(Mod, TEXT("Recipe_Pipeline"), TEXT("Recipe_PipeSupport"), NoPipeSupports, NoPoles);
        Supports<AFGPipelineHologram>(Mod, TEXT("Recipe_PipeHyper"), TEXT("Recipe_PipeHyperSupport"), NoPipeSupports, NoPoles);

        // Lifts
        UClass *Lift = LoadClass<UFGRecipe>(nullptr, TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_ConveyorLiftMk1.Recipe_ConveyorLiftMk1_C"));
        auto Cap = [&](float Setting) {
            CurrentSettings[LiftHeight] = Setting;
            auto *Hologram = Lift ? Cast<AFGConveyorLiftHologram>(AFGHologram::SpawnHologramFromRecipe(Lift, Mod, FVector(0., 0., 50000.))) : nullptr;
            const float Height = Hologram ? FHypertweaksAccess::LiftCap(Hologram) : -1.f;
            if (Hologram)
                Hologram->Destroy();
            return Height;
        };
        const float Own = Cap(0.f), Low = Cap(10.f), High = Cap(500.f);
        CurrentSettings[LiftHeight] = 0.f;
        Check(Own > 0.f && Low == Own && High == 50000.f, FString::Printf(TEXT("lift cap %.0f cm, at 10 m %.0f, at 500 m %.0f"), Own, Low, High));

        // Belts, pipes, hypertubes, rails and power lines
        Length<AFGConveyorBeltHologram>(Mod, TEXT("Recipe_ConveyorBeltMk1"), 50.f, 200.f, UFGCDConveyorTooLong::StaticClass());
        Length<AFGPipelineHologram>(Mod, TEXT("Recipe_Pipeline"), 50.f, 200.f, UFGCDPipeTooLong::StaticClass());
        Length<AFGPipelineHologram>(Mod, TEXT("Recipe_PipeHyper"), 50.f, 200.f, UFGCDPipeTooLong::StaticClass());
        Length<AFGRailroadTrackHologram>(Mod, TEXT("Recipe_RailroadTrack"), 90.f, 200.f, UFGCDTrackTooLong::StaticClass());
        UClass *PoleClass = LoadClass<AFGBuildable>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/PowerPoleMk1/Build_PowerPoleMk1.Build_PowerPoleMk1_C"));
        UClass *WireRecipe = LoadClass<UFGRecipe>(nullptr, TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_PowerLine.Recipe_PowerLine_C"));
        Check(PoleClass && WireRecipe, TEXT("found the power pole and line"));
        if (PoleClass && WireRecipe)
        {
            AFGBuildable *Poles[3];
            UFGPowerConnectionComponent *Ends[3];
            const float Away[] = {0.f, 50.f, 250.f};
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FTransform At(FVector(Away[Index] * 100., 0., 50000.));
                Poles[Index] = AFGBuildableSubsystem::Get(World)->BeginSpawnBuildable(PoleClass, At);
                Poles[Index]->FinishSpawning(At);
                Ends[Index] = Poles[Index]->FindComponentByClass<UFGPowerConnectionComponent>();
            }
            auto Links = [&](float Setting) {
                CurrentSettings[PowerLinks] = Setting;
                const int32 Most = Ends[0]->GetMaxNumConnections();
                CurrentSettings[PowerLinks] = 0.f;
                return Most;
            };
            const int32 OwnLinks = Links(0.f), FewLinks = Links(1.f), ManyLinks = Links(20.f);
            Check(OwnLinks > 1 && FewLinks == OwnLinks && ManyLinks == 20, FString::Printf(TEXT("lines on a power pole %d, at 1 %d, at 20 %d"), OwnLinks, FewLinks, ManyLinks));
            auto TooLong = [&](float Setting, int32 To) {
                CurrentSettings[WireLength] = Setting;
                auto *Wire = Cast<AFGWireHologram>(AFGHologram::SpawnHologramFromRecipe(WireRecipe, Mod, FVector(0., 0., 50000.)));
                const int32 Result = Wire ? FHypertweaksAccess::WireTooLong(Wire, Ends[0], Ends[To]) : -1;
                if (Wire)
                    Wire->Destroy();
                CurrentSettings[WireLength] = 0.f;
                return Result;
            };
            const int32 Near = TooLong(0.f, 1), Far = TooLong(0.f, 2), Raised = TooLong(300.f, 2), Under = TooLong(200.f, 2);
            Check(Near == 0 && Far == 1 && Raised == 0 && Under == 1, FString::Printf(TEXT("power line too long? 50 m %d, 250 m %d, set to 300 m %d, set to 200 m %d"), Near, Far, Raised, Under));
            for (AFGBuildable *Pole : Poles)
                Pole->Destroy();
        }
        Headings();
        Zoops(Mod);
        Grass(Mod);
        Mod->SetTime(21.f);
        Mod->LockTime(true);
        Mod->SetWeather(EHypertweaksWeather::Rain);
        bLeftLocked = true;
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST done, %d failed"), Failures);
    }
};
