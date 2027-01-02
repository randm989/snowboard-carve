#include "LifeActor.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "QuickMesh.h"
#include "RideLook.h"
#include "RideMeasure.h"
#include "RideSound.h"
#include "SceneryActor.h"
#include "Sound/SoundBase.h"

ALife::ALife()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // like the scenery, which moves the lift
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UQuickMesh>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->ComponentTags.Add(TEXT("life")); // for RideMeasure.h
}

void ALife::Build(const board::Course& Course, AScenery& InScenery, board::Blasts& Blasts)
{
	if (Scenery != &InScenery)
	{
		Scenery = &InScenery;
		AddTickPrerequisiteActor(Scenery);
	}
	Life = MakeUnique<board::Life>(Course, Scenery->GetAround());
	Life->setLight(Scenery->GetDaylight(), &Scenery->GetShadeMap());
	Life->blasts = &Blasts;
	Life->shuffle(static_cast<uint32>(FMath::Rand())); // or the same animals would come to the same jump in every game
	if (Sounds.IsEmpty())
	{
		const URideSound* Set = GetDefault<URideSound>();
		Sounds = {Set->Flutter.LoadSynchronous(), Set->Flump.LoadSynchronous(), Set->Call.LoadSynchronous(), Set->Blast.LoadSynchronous(), Set->Snapped.LoadSynchronous()};
	}
}

void ALife::Clear()
{
	Life.Reset();
	Under = nullptr;
	Mesh->SetVisibility(false);
}

void ALife::Calm()
{
	if (Life)
	{
		Life->gusts.tune.most = 0;
		Life->gusts.clear();
	}
}

void ALife::SetBank(const board::Vec3& From, const board::Vec3& Way, double Age)
{
	if (Life)
	{
		Life->bank(From, Way, Age);
	}
}

void ALife::Restored()
{
	if (Life)
	{
		Life->restored();
	}
}

void ALife::Restart(const board::State& State)
{
	if (Life)
	{
		Life->reset(State);
	}
}

void ALife::Update(const rider::Animator& Animator, const board::State& State, board::Snow& Snow, double DeltaSeconds, float Volume)
{
	const FTimedWork Timed(EWork::Life);
	if (!Life)
	{
		return;
	}
	Life->breathe(Animator, State);
	Life->update(State, Snow, DeltaSeconds);
	Scenery->Sway(Life->gusts.shaken);
	Scenery->FoldTrees(Life->blasts->snaps.bent);
	Under = &Snow;
	for (int32 Index = 0; Index < Sounds.Num(); ++Index)
	{
		const float Loud = static_cast<float>(Life->heard[Index]) * Volume;
		if (Sounds[Index] && Loud > 0.01f)
		{
			UGameplayStatics::PlaySound2D(this, Sounds[Index], Loud);
		}
	}
	Life->hush();
}

void ALife::Tick(float DeltaSeconds)
{
	const FTimedWork Timed(EWork::Life);
	Super::Tick(DeltaSeconds);
	if (Life && Under)
	{
		Life->emptyChair = EmptyChair;
		Life->emptyAlso.assign(TakenChairs.GetData(), TakenChairs.GetData() + TakenChairs.Num());
		Life->setLight(Scenery->GetDaylight(), &Scenery->GetShadeMap()); // the day goes by
		Life->draw(*Under, Scenery->GetLiftSeconds());
		Under = nullptr;
		Show(static_cast<int32>(Life->mesh.vertices.size()));
	}
}

/** Sends the triangles to the screen. */
void ALife::Show(int32 Count)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideSendLife);
	const TSharedRef<FQuickCorners> Corners = Mesh->Borrow(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const board::Shape::Vertex& Vertex = Life->mesh.vertices[Index];
		const uint8 Tone = static_cast<uint8>(255.0f * FMath::Clamp(Vertex.tone, 0.0f, 1.0f));
		Corners->Set(Index, FVector3f(Vertex.x, Vertex.y, Vertex.z) * 100.0f, FVector3f(Vertex.nx, Vertex.ny, Vertex.nz), FColor(Tone, Tone, Tone));
	}
	if (!Mesh->OverrideMaterials.Num())
	{
		Mesh->SetMaterial(0, GetDefault<URideLook>()->Prop.LoadSynchronous());
	}
	Mesh->Send(Corners);
}
