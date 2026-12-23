#pragma once

#include "Scenery.h"

class UMaterialInterface;
class UObject;
class UStaticMesh;

/** Builds a mesh that can be drawn many times. Its tone goes in the vertex colour. */
UStaticMesh* MakeShapeMesh(UObject* Outer, const board::Shape& Shape, UMaterialInterface* Material);
