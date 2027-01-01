#include "RideHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalRenderResources.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "LoadTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OpeningFilm.h"
#include "RideLook.h"
#include "RideMeasure.h"
#include "RidePhotos.h"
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
	const FLoadTime Time(TEXT("the menus' pictures"));
	Picture = GetDefault<URideLook>()->Ui.LoadSynchronous();
	if (!Picture)
	{
		UE_LOG(LogTemp, Error, TEXT("No picture for the menus. Run Look/make_look.py."));
	}
	FindPaintings();
}

void ARideHUD::FindPaintings()
{
	for (const TCHAR* Folder : {TEXT("BoardSim/data/menu"), TEXT("BoardSim/data/private/menu")}) // the second wins
	{
		const FString Path = FPaths::Combine(FPaths::ProjectDir(), Folder);
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Path / TEXT("*.png")), true, false);
		for (const FString& File : Files)
		{
			// A PNG says its width and height in bytes 16 to 23, highest first.
			TArray<uint8> Data;
			if (!FFileHelper::LoadFileToArray(Data, *(Path / File), FILEREAD_Silent) || Data.Num() < 24)
			{
				continue;
			}
			const auto Number = [&Data](int32 At) { return double(Data[At + 2] * 256 + Data[At + 3]); };
			if (Number(16) > 0.0 && Number(20) > 0.0)
			{
				const FString Name = FPaths::GetBaseFilename(File);
				PaintingFiles.Add(Name, Path / File);
				ui::paintings()[TCHAR_TO_UTF8(*Name)] = Number(16) / Number(20);
			}
		}
	}
}

const FTexture* ARideHUD::GetPainting(const FString& Name)
{
	if (const ARiderPawn* Rider = Cast<ARiderPawn>(GetOwningPawn())) // made on the way down, and never kept here
	{
		if (const FTexture* Photo = Rider->GetPhotos().Find(Name))
		{
			return Photo;
		}
	}
	TObjectPtr<UTexture2D>* Known = Paintings.Find(Name);
	if (!Known)
	{
		const FString* File = PaintingFiles.Find(Name);
		Known = &Paintings.Add(Name, File ? FImageUtils::ImportFileAsTexture2D(*File) : nullptr);
		if (!*Known)
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not read the painting %s."), *Name);
		}
	}
	return *Known ? (*Known)->GetResource() : nullptr;
}

void ARideHUD::DrawHUD()
{
	const FTimedWork Timed(EWork::Menus);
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
	const auto Flush = [&](const FTexture* From)
	{
		if (From && Triangles.Num() > 0) // an item must never be made empty
		{
			FCanvasTriangleItem Item(Triangles, From);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
		}
		Triangles.Reset();
	};
	const std::vector<ui::Hung>& Hung = Rider->GetHung();
	size_t Next = 0;
	for (size_t Index = 0; Index + 2 < List.size(); Index += 3)
	{
		if (Next < Hung.size() && Index == Hung[Next].at)
		{
			Flush(Texture);
		}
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
		if (Next < Hung.size() && Index == Hung[Next].at + 3) // the second and last of a painting
		{
			Flush(GetPainting(UTF8_TO_TCHAR(Hung[Next++].name.c_str())));
		}
	}
	Flush(Texture);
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
