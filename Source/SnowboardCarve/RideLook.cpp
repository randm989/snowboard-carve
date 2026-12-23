#include "RideLook.h"

#include "Components/MeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

UMaterialInterface* URideLook::Material(ELook Look, UObject* Outer)
{
	const URideLook* Set = GetDefault<URideLook>();
	const TSoftObjectPtr<UMaterialInterface>* Chosen = nullptr;
	FLinearColor Color = FLinearColor::Black;
	const auto Pick = [&](const TSoftObjectPtr<UMaterialInterface>& Material, float Grey)
	{
		Chosen = &Material;
		Color = FLinearColor(Grey, Grey, Grey);
	};
	switch (Look)
	{
	case ELook::Metal: Pick(Set->Metal, 0.12f); break;
	case ELook::Rock: Pick(Set->Rock, 0.2f); break;
	case ELook::Pole: Pick(Set->Pole, 0.03f); break;
	case ELook::Mark: Color = FLinearColor(0.6f, 0.05f, 0.02f); break; // the red that the ink pass keeps
	}
	if (Chosen)
	{
		if (UMaterialInterface* Made = Chosen->LoadSynchronous())
		{
			return Made;
		}
	}
	UMaterialInterface* Base = Set->Flat.LoadSynchronous();
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	UMaterialInstanceDynamic* Plain = UMaterialInstanceDynamic::Create(Base, Outer);
	Plain->SetVectorParameterValue(TEXT("Color"), Color);
	return Plain;
}

void URideLook::Paint(UMeshComponent* Mesh, ELook Look)
{
	Mesh->SetMaterial(0, Material(Look, Mesh));
}

UStaticMesh* URideLook::Shape(const TCHAR* Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
}
