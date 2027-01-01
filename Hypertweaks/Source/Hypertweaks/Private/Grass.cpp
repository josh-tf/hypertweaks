// No grass under buildings. The landscape's own grass goes with the engine's boxes in which it doesn't grow; ferns, bushes
// and the like are placed one by one in the map, and are shrunk out of sight. Every machine does this for itself, and nothing is saved.
#include "Grass.h"
#include "Hypertweaks.h"
#include "Settings.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildablePipeBase.h"
#include "Buildables/FGBuildableRailroadTrack.h"
#include "Buildables/FGBuildableWire.h"
#include "EngineUtils.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGLightweightBuildableSubsystem.h"
#include "InstancedFoliageActor.h"
#include "LandscapeProxy.h"
#include "TimerManager.h"

namespace
{
constexpr double Strip = 100.;  // cm
constexpr double Below = 150.; // grass this far under a building still reaches it
constexpr double Hidden = 1e-5; // times its size: the engine drops the collision of something this small
constexpr double Tree = 300.;  // cm from its middle: a plant that reaches further is a tree, and stays

// Everything that stands on the ground: Do(size, place).
template <class T> void ForEachBuilding(const UWorld *World, T Do)
{
    // Foundations, walls and the like, which the game keeps in lists instead of as actors.
    for (TActorIterator<AFGLightweightBuildableSubsystem> It(World); It; ++It)
        for (const auto &[Class, Pieces] : It->GetAllLightweightBuildableInstances())
            for (const FRuntimeBuildableInstanceData &Piece : Pieces)
                if (Piece.IsValid() && Piece.BoundingBox.IsValid)
                    Do(Piece.BoundingBox, Piece.Transform);
    for (TActorIterator<AFGBuildable> It(World); It; ++It)
        if (!It->GetIsLightweightTemporary() && !It->IsHidden() && !It->IsA<AFGBuildableConveyorBase>() && !It->IsA<AFGBuildablePipeBase>() &&
            !It->IsA<AFGBuildableRailroadTrack>() && !It->IsA<AFGBuildableWire>()) // long and thin: their boxes cover far more than they do
            if (const FBox Size = It->GetCombinedClearanceBox(); Size.IsValid && Size.GetVolume() > 0.)
                Do(Size, It->GetActorTransform());
}
} // namespace

void AddFootprint(TArray<FBox> &Boxes, const FBox &Size, const FTransform &At)
{
    FBox Around = Size.TransformBy(At);
    Around.Min.Z -= Below;
    const FRotator Turn = At.Rotator();
    const double Quarter = FMath::Abs(FMath::UnwindDegrees(Turn.Yaw * 4.)) / 4.; // how far from facing along an axis
    if (Quarter < 1. || FMath::Abs(Turn.Pitch) > 1. || FMath::Abs(Turn.Roll) > 1.)
    {
        // Whole centimetres, so that neighbours share their edges exactly.
        Boxes.Emplace(FVector(FMath::RoundToDouble(Around.Min.X), FMath::RoundToDouble(Around.Min.Y), FMath::RoundToDouble(Around.Min.Z)),
                      FVector(FMath::RoundToDouble(Around.Max.X), FMath::RoundToDouble(Around.Max.Y), FMath::RoundToDouble(Around.Max.Z)));
        return;
    }
    const FVector Corners[] = {At.TransformPosition(Size.Min), At.TransformPosition(FVector(Size.Max.X, Size.Min.Y, Size.Min.Z)),
                               At.TransformPosition(FVector(Size.Max.X, Size.Max.Y, Size.Min.Z)), At.TransformPosition(FVector(Size.Min.X, Size.Max.Y, Size.Min.Z))};
    // Strips on the world's own grid, so those of neighbours line up and join.
    for (double X = FMath::FloorToDouble(Around.Min.X / Strip) * Strip; X < Around.Max.X; X += Strip)
    {
        const double Middle = X + Strip / 2.;
        double Low = MAX_dbl, High = -MAX_dbl;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const FVector &A = Corners[Index], &B = Corners[(Index + 1) % 4];
            if ((A.X < Middle) == (B.X < Middle))
                continue;
            const double Y = FMath::Lerp(A.Y, B.Y, (Middle - A.X) / (B.X - A.X));
            Low = FMath::Min(Low, Y);
            High = FMath::Max(High, Y);
        }
        Low = FMath::RoundToDouble(Low / Strip) * Strip;
        High = FMath::RoundToDouble(High / Strip) * Strip;
        if (Low < High)
            Boxes.Emplace(FVector(X, Low, FMath::RoundToDouble(Around.Min.Z)), FVector(X + Strip, High, FMath::RoundToDouble(Around.Max.Z)));
    }
}

void JoinBoxes(TArray<FBox> &Boxes)
{
    for (const int32 Along : {1, 0}) // along the strips first
    {
        const int32 Across = 1 - Along;
        const auto Row = [Across](const FBox &Box) { return MakeTuple(Box.Min.Z, Box.Max.Z, Box.Min[Across], Box.Max[Across]); };
        Boxes.Sort([&](const FBox &A, const FBox &B) { return MakeTuple(Row(A), A.Min[Along], A.Max[Along]) < MakeTuple(Row(B), B.Min[Along], B.Max[Along]); });
        int32 Count = 0;
        for (const FBox Box : Boxes)
            if (Count > 0 && Row(Boxes[Count - 1]) == Row(Box) && Box.Min[Along] <= Boxes[Count - 1].Max[Along] + 1.)
                Boxes[Count - 1].Max[Along] = FMath::Max(Boxes[Count - 1].Max[Along], Box.Max[Along]);
            else
                Boxes[Count++] = Box;
        Boxes.SetNum(Count);
    }
}

TArray<FBox> BoxesWithoutGrass(const UWorld *World)
{
    TArray<FBox> Boxes;
    ForEachBuilding(World, [&](const FBox &Size, const FTransform &At) { AddFootprint(Boxes, Size, At); });
    JoinBoxes(Boxes);
    return Boxes;
}

// Hides the plants that stand in these boxes and brings back the others.
static void TunePlants(UHierarchicalInstancedStaticMeshComponent *Plants, const TArray<FBox> &Boxes)
{
    const double Top = Plants->GetStaticMesh()->GetBoundingBox().Max.Z;
    const FTransform &Origin = Plants->GetComponentTransform();
    for (int32 Index = 0; Index < Plants->PerInstanceSMData.Num(); ++Index)
    {
        FMatrix Own = Plants->PerInstanceSMData[Index].Transform;
        const bool bHidden = Own.GetScaledAxis(EAxis::Z).Size() < Hidden * 100.;
        if (bHidden)
            Own = FScaleMatrix(1. / Hidden) * Own; // as the map has it
        const FVector Root = Origin.TransformPosition(Own.GetOrigin());
        const double Reach = Root.Z + Top * Own.GetScaledAxis(EAxis::Z).Size();
        const bool bUnder = Boxes.ContainsByPredicate([&](const FBox &Box) { return Box.IsInsideXY(Root) && Root.Z <= Box.Max.Z && Reach >= Box.Min.Z + Below; });
        if (bUnder == bHidden)
            continue;
        FTransform Place(Own);
        if (bUnder)
            Place.SetScale3D(Place.GetScale3D() * Hidden);
        Plants->UpdateInstanceTransform(Index, Place, false, true, true); // stays where it is: the game knows a plant by its place
    }
}

static void TuneCell(const AInstancedFoliageActor *Foliage, const TArray<FBox> &Boxes)
{
    TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent *> Kinds(Foliage);
    for (UHierarchicalInstancedStaticMeshComponent *Kind : Kinds)
        if (Kind->GetStaticMesh() && Kind->GetStaticMesh()->GetBounds().BoxExtent.GetMax() <= Tree)
            TunePlants(Kind, Boxes);
}

// Plants load and unload with the map around you, so new cells are looked at even when nothing was built. A server has
// them all, over three million, so only the cells where something changed have their plants looked at.
void AHypertweaksSubsystem::UpdatePlants(bool bBuilt)
{
    for (auto It = Plants.CreateIterator(); It; ++It)
        if (!It.Key().IsValid())
            It.RemoveCurrent();
    for (TActorIterator<AInstancedFoliageActor> Foliage(GetWorld()); Foliage; ++Foliage)
    {
        FHypertweaksPlantCell *Cell = Plants.Find(*Foliage);
        if (Cell && !bBuilt)
            continue;
        if (!Cell)
            Cell = &Plants.Add(*Foliage, {Foliage->GetComponentsBoundingBox(true), {}});
        TArray<FBox> Near = NoGrassBoxes.FilterByPredicate([&](const FBox &Box) { return Box.Intersect(Cell->Area); });
        if (Near == Cell->Boxes)
            continue;
        TuneCell(*Foliage, Near);
        Cell->Boxes = MoveTemp(Near);
    }
}

// ponytail: looks at every building each time, and makes all the boxes again when one changed. Split the world into tiles
// if that ever shows in a huge factory. Looking beats listening here: clients, blueprints and loading each add buildings their own way.
void AHypertweaksSubsystem::UpdateGrass()
{
    uint64 Built = 1;
    ForEachBuilding(GetWorld(), [&](const FBox &, const FTransform &At) {
        const FVector Place = At.GetLocation();
        // Added up, so the order doesn't matter: the game reuses the places of what was dismantled.
        Built += CityHash64WithSeed(reinterpret_cast<const char *>(&Place), sizeof(Place), GetTypeHash(At.Rotator().Yaw));
    });
    const bool bBuilt = Built != GrassBuilt;
    if (bBuilt)
        NoGrassBoxes = BoxesWithoutGrass(GetWorld());
    GrassBuilt = Built;
    UpdatePlants(bBuilt);
    if (!bBuilt || IsRunningDedicatedServer()) // a server draws no grass, but does bump into plants
        return;
    const TArray<FBox> &Boxes = NoGrassBoxes;
    for (int32 Index = Boxes.Num(); Index < GrassBoxes.Num(); ++Index)
        ALandscapeProxy::RemoveExclusionBox(GrassBoxes[Index].Get());
    if (Boxes.Num() < GrassBoxes.Num())
        GrassBoxes.SetNum(Boxes.Num());
    while (GrassBoxes.Num() < Boxes.Num())
        GrassBoxes.Add(NewObject<UHypertweaksGrassBox>(this));
    for (int32 Index = 0; Index < Boxes.Num(); ++Index)
        ALandscapeProxy::AddExclusionBox(GrassBoxes[Index].Get(), Boxes[Index]); // or moves it
    UE_LOG(LogHypertweaks, Verbose, TEXT("No grass in %d boxes"), Boxes.Num());
}

void AHypertweaksSubsystem::ClearGrass()
{
    GetWorldTimerManager().ClearTimer(GrassTimer);
    for (const auto &Box : GrassBoxes)
        ALandscapeProxy::RemoveExclusionBox(Box.Get());
    GrassBoxes.Reset();
    for (const auto &[Foliage, Cell] : Plants)
        if (Foliage.IsValid() && !Cell.Boxes.IsEmpty())
            TuneCell(Foliage.Get(), {});
    Plants.Reset();
    NoGrassBoxes.Reset();
    GrassBuilt = 0;
}
