// In-game checks for every setting, on a dedicated server with nobody on it. Test builds only: scripts/self-test.sh.
#include "Buildables/FGBuildableResourceExtractorBase.h"
#include "FGBuildableSubsystem.h"
#include "Hologram/FGHologram.h"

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
    static float Heal(AFGCharacterPlayer *Player, float Seconds)
    {
        const float Before = Player->GetHealthComponent()->GetCurrentHealth();
        Player->TickHealthGeneration(Seconds);
        return Player->GetHealthComponent()->GetCurrentHealth() - Before;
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
        for (int32 Index = 0; Index < SettingCount; ++Index)
            CurrentSettings[Index] = SettingInfo[Index].Default;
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
            AFGUnlockSubsystem::Get(World)->UnlockInventorySlots(5);
            Check(Bag->GetSizeLinear() == Slots + 55, FString::Printf(TEXT("5 unlocked on top: %d"), Bag->GetSizeLinear()));
            auto *Second = World->SpawnActor<AFGCharacterPlayer>(PlayerClass, FTransform(FVector(0., 0., 60000.)), Always);
            Check(Second->GetInventory()->GetSizeLinear() == Slots + 55, FString::Printf(TEXT("a player joining later has them too: %d"), Second->GetInventory()->GetSizeLinear()));
            Second->Destroy();
            const int32 Had = Bag->GetNumItems(Plate); // the starting items
            Bag->AddStackToIndex(Slots + 20, FInventoryStack(7, Plate));
            Set(Mod, InventorySlots, 0.f);
            Check(Bag->GetSizeLinear() == Slots + 21 && Bag->GetNumItems(Plate) == Had + 7 && Mod->bSlotsAdded, FString::Printf(TEXT("off with an item in an extra slot keeps it: %d slots, %d plates"), Bag->GetSizeLinear(), Bag->GetNumItems(Plate)));
            Bag->Empty();
            Mod->Apply();
            Check(Bag->GetSizeLinear() == Slots + 5 && !Mod->bSlotsAdded, FString::Printf(TEXT("emptied, the extra slots go: %d"), Bag->GetSizeLinear()));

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
            Player->Destroy();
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
        }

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
        UE_LOG(LogHypertweaks, Display, TEXT("SELFTEST done, %d failed"), Failures);
    }
};
