#include "RideLook.h"

#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

UMaterialInterface* URideLook::Material(ELook Look, UObject* Outer, float Amount)
{
	const URideLook* Set = GetDefault<URideLook>();
	const FLinearColor SnowColor(0.82f, 0.87f, 0.95f);
	const TSoftObjectPtr<UMaterialInterface>* Chosen = nullptr;
	FLinearColor Color = SnowColor;
	switch (Look)
	{
	case ELook::Snow: Chosen = &Set->Snow; break;
	case ELook::Ice: Chosen = &Set->Ice; Color = FLinearColor(0.25f, 0.5f, 0.9f); break;
	case ELook::GroomLine: Chosen = &Set->GroomLine; Color = FLinearColor(0.60f, 0.70f, 0.86f); break;
	case ELook::Metal: Chosen = &Set->Metal; Color = FLinearColor(0.2f, 0.24f, 0.3f); break;
	case ELook::Rock: Chosen = &Set->Rock; Color = FLinearColor(0.13f, 0.13f, 0.15f); break;
	case ELook::Trunk: Chosen = &Set->Trunk; Color = FLinearColor(0.07f, 0.04f, 0.025f); break;
	case ELook::Leaves: Chosen = &Set->Leaves; Color = FLinearColor(0.03f, 0.08f, 0.05f); break;
	case ELook::Track: Chosen = &Set->Track; Color = FLinearColor(0.42f, 0.55f, 0.78f); break;
	case ELook::Spray: Chosen = &Set->Spray; Color = FLinearColor(0.95f, 0.97f, 1.0f); break;
	case ELook::Board: Chosen = &Set->Board; Color = FLinearColor(0.75f, 0.09f, 0.03f); break;
	case ELook::Clothes: Chosen = &Set->Clothes; Color = FLinearColor(0.02f, 0.04f, 0.09f); break;
	case ELook::Jacket: Chosen = &Set->Jacket; Color = FLinearColor(0.85f, 0.4f, 0.03f); break;
	case ELook::Helmet: Chosen = &Set->Helmet; Color = FLinearColor(0.01f, 0.01f, 0.02f); break;
	case ELook::Lens: Chosen = &Set->Lens; Color = FLinearColor(0.1f, 0.6f, 0.9f); break;
	case ELook::RedPole: Color = FLinearColor(0.65f, 0.05f, 0.02f); break;
	case ELook::BluePole: Color = FLinearColor(0.02f, 0.12f, 0.65f); break;
	case ELook::DarkPole: Color = FLinearColor(0.015f, 0.02f, 0.03f); break;
	}
	if (Chosen)
	{
		if (UMaterialInterface* Made = Chosen->LoadSynchronous())
		{
			return Made;
		}
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* Plain = UMaterialInstanceDynamic::Create(Base, Outer);
	Plain->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(SnowColor, Color, Amount));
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
