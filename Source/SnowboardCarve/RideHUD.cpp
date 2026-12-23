#include "RideHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalRenderResources.h"
#include "OpeningFilm.h"
#include "RideLook.h"
#include "RiderPawn.h"
#include "TextureResource.h"

namespace
{
	/** The canvas takes light and raises it to 1 / 2.2 on the way to the screen, so this undoes that. */
	FLinearColor ToCanvas(const ui::Color& Color)
	{
		return FLinearColor(FMath::Pow(Color.r, 2.2f), FMath::Pow(Color.g, 2.2f), FMath::Pow(Color.b, 2.2f), Color.a);
	}
}

void ARideHUD::BeginPlay()
{
	Super::BeginPlay();
	Picture = GetDefault<URideLook>()->Ui.LoadSynchronous();
	if (!Picture)
	{
		UE_LOG(LogTemp, Error, TEXT("No picture for the menus. Run Look/make_look.py."));
	}
}

void ARideHUD::DrawHUD()
{
	Super::DrawHUD();
	ARiderPawn* Rider = Cast<ARiderPawn>(GetOwningPawn());
	if (!Rider || !Canvas || Canvas->SizeX < 1 || Canvas->SizeY < 1)
	{
		return;
	}
	const FTexture* Texture = Picture ? Picture->GetResource() : nullptr;
	if (!Texture)
	{
		DrawText(TEXT("No picture for the menus. Run Look/make_look.py."), FLinearColor::Black, 20.0f, 20.0f);
		return;
	}

	DrawFilm(*Rider);
	const std::vector<ui::Vertex>& List = Rider->DrawUi(static_cast<double>(Canvas->SizeX) / Canvas->SizeY);
	const double Scale = Canvas->SizeY / ui::Canvas::height;
	const auto Place = [Scale](const ui::Vertex& V) { return FVector2D(V.x * Scale, V.y * Scale); };
	TArray<FCanvasUVTri> Triangles;
	Triangles.Reserve(static_cast<int32>(List.size() / 3));
	ui::Color Last;
	FLinearColor LastLight = ToCanvas(Last);
	const auto Light = [&](const ui::Color& Color) // whole words share one colour
	{
		if (Color.r != Last.r || Color.g != Last.g || Color.b != Last.b || Color.a != Last.a)
		{
			Last = Color;
			LastLight = ToCanvas(Color);
		}
		return LastLight;
	};
	for (size_t Index = 0; Index + 2 < List.size(); Index += 3)
	{
		const ui::Vertex &A = List[Index], &B = List[Index + 1], &C = List[Index + 2];
		FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
		Triangle.V0_Pos = Place(A);
		Triangle.V1_Pos = Place(B);
		Triangle.V2_Pos = Place(C);
		Triangle.V0_UV = FVector2D(A.u, A.v);
		Triangle.V1_UV = FVector2D(B.u, B.v);
		Triangle.V2_UV = FVector2D(C.u, C.v);
		Triangle.V0_Color = Light(A.color);
		Triangle.V1_Color = Light(B.color);
		Triangle.V2_Color = Light(C.color);
	}
	if (Triangles.Num() > 0)
	{
		FCanvasTriangleItem Item(Triangles, Texture); // must never be made empty
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
}

void ARideHUD::DrawFilm(const ARiderPawn& Rider)
{
	const double Cover = Rider.GetFilmCover();
	if (Cover <= 0.0)
	{
		return;
	}
	// The film is on paper too, so paper fills the rest of the screen.
	const auto Fill = [&](const FTexture* Texture, const FVector2D& Size, FLinearColor Color)
	{
		Color.A = static_cast<float>(Cover);
		FCanvasTileItem Item((FVector2D(Canvas->SizeX, Canvas->SizeY) - Size) / 2.0, Texture, Size, Color);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	};
	Fill(GWhiteTexture, FVector2D(Canvas->SizeX, Canvas->SizeY), ToCanvas({0.847f, 0.8f, 0.722f, 1.0f}));
	double Aspect = 1.0;
	if (const FTexture* Texture = Rider.GetFilm().GetPicture(Aspect))
	{
		const double Width = FMath::Min<double>(Canvas->SizeX, Canvas->SizeY * Aspect);
		Fill(Texture, FVector2D(Width, Width / Aspect), FLinearColor::White);
	}
}
