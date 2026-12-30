#pragma once

#include "Scenery.h"

class UMaterialInterface;
class UObject;
class UStaticMesh;

/** Builds a mesh that can be drawn many times. Its tone goes in the vertex colour. */
UStaticMesh* MakeShapeMesh(UObject* Outer, const board::Shape& Shape, UMaterialInterface* Material);

/**
 * The string of lights for one kind of tree: a square a bulb, which Look/bulbs.hlsl turns to the eye and sizes. The first UV
 * is the corner, from -1 to 1, and the second the bulb's number.
 */
UStaticMesh* MakeBulbMesh(UObject* Outer, int32 TreeKind, UMaterialInterface* Material);

/** Tracks that glow, with the same material, which widens them. Put it at RibbonFoot: its material takes that for the foot of a tree, so it is where none stands. */
inline const FVector RibbonFoot(-500000.0, 0.0, 0.0);
UStaticMesh* MakeRibbonMesh(UObject* Outer, const std::vector<std::vector<board::Vec3>>& Lines, UMaterialInterface* Material);

/** Reads the models that are kept out of the repository, the first time. Call it before anything they stand in for is made. */
void GiveModels();
