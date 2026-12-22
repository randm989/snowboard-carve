#include "RideLook.h"

#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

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
	case ELook::Trunk: Pick(Set->Trunk, 0.04f); break;
	case ELook::Leaves: Pick(Set->Leaves, 0.09f); break;
	case ELook::Board: Pick(Set->Board, 0.03f); break;
	case ELook::Clothes: Pick(Set->Clothes, 0.05f); break;
	case ELook::Jacket: Pick(Set->Jacket, 0.08f); break;
	case ELook::Helmet: Pick(Set->Helmet, 0.04f); break;
	case ELook::Lens: Pick(Set->Lens, 0.5f); break;
	case ELook::Boots: Pick(Set->Boots, 0.03f); break;
	case ELook::Gloves: Pick(Set->Gloves, 0.04f); break;
	case ELook::Pole: Pick(Set->Pole, 0.03f); break;
	case ELook::Scarf:
		Pick(Set->Scarf, 0.0f);
		Color = FLinearColor(0.75f, 0.16f, 0.07f); // the one colour the ink pass keeps
		break;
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
