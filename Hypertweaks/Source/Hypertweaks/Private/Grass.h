#pragma once
#include "CoreMinimal.h"

/** Boxes that together cover the ground under what is built: far fewer than there are buildings, as a floor becomes a few. */
TArray<FBox> BoxesWithoutGrass(const UWorld *World);
/** Something of this size, at this place. Turned ones become strips, as the engine only takes boxes along the world's axes. */
void AddFootprint(TArray<FBox> &Boxes, const FBox &Size, const FTransform &At);
/** Joins boxes that lie side by side into longer ones. */
void JoinBoxes(TArray<FBox> &Boxes);
