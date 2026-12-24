#pragma once

#include "Scenery.h"

class UMaterialInterface;
class UObject;
class UStaticMesh;

/** Builds a mesh that can be drawn many times. Its tone goes in the vertex colour. */
UStaticMesh* MakeShapeMesh(UObject* Outer, const board::Shape& Shape, UMaterialInterface* Material);

/** Reads the models that are kept out of the repository, the first time. Call it before anything they stand in for is made. */
void GiveModels();
