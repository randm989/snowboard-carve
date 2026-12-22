#include "RiderPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TestCourse.h"

namespace
{
	constexpr double StepSeconds = 1.0 / 120.0;
	constexpr double ToCentimetres = 100.0;
	constexpr int32 TrackPieces = 1500, SprayPieces = 300;
	// Twist lets go quickly, so the board stays where it was turned.
	constexpr double KeyRelease = 1.2, TwistRelease = 10.0;

	FVector ToUnreal(const board::Vec3& V) { return FVector(V.x, V.y, V.z); }
	double EaseOut(double T) { return 1.0 - FMath::Square(1.0 - FMath::Clamp(T, 0.0, 1.0)); }
}

ARiderPawn::ARiderPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Rider = CreateDefaultSubobject<USceneComponent>(TEXT("Rider"));
	Rider->SetupAttachment(RootComponent);
	Deck = CreateDefaultSubobject<USceneComponent>(TEXT("Deck"));
	Deck->SetupAttachment(Rider);
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Rider);
	Facing = CreateDefaultSubobject<USceneComponent>(TEXT("Facing"));
	Facing->SetupAttachment(Body);
	Track = AddLoose(TEXT("Track"));
	Spray = AddLoose(TEXT("Spray"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(80.0f);
	// Snow should read as white, which automatic exposure would pull to grey, so it is fixed.
	Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
	Camera->PostProcessSettings.AutoExposureBias = 0.45f;
}

/** Pieces that stay in the world instead of following the rider. */
UInstancedStaticMeshComponent* ARiderPawn::AddLoose(const TCHAR* Name)
{
	UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	return Mesh;
}

UStaticMeshComponent* ARiderPawn::AddShape(const TCHAR* Shape, USceneComponent* Parent, const FVector& Location, const FRotator& Rotation, const FVector& Size, ELook Look)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetStaticMesh(URideLook::Shape(Shape));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetupAttachment(Parent);
	Mesh->SetRelativeLocationAndRotation(Location, Rotation);
	Mesh->SetRelativeScale3D(Size / 100.0);
	URideLook::Paint(Mesh, Look);
	Mesh->RegisterComponent();
	return Mesh;
}

void ARiderPawn::BeginPlay()
{
	Super::BeginPlay();

	const FRotator Straight = FRotator::ZeroRotator;
	AddShape(TEXT("Cube"), Deck, FVector(0, 0, 1.5), Straight, FVector(124, 28, 1.6), ELook::Board);
	AddShape(TEXT("Cylinder"), Deck, FVector(62, 0, 1.5), Straight, FVector(28, 28, 1.6), ELook::Board);
	AddShape(TEXT("Cylinder"), Deck, FVector(-62, 0, 1.5), Straight, FVector(28, 28, 1.6), ELook::Board);
	// A regular rider's toes, chest and eyes point to the board's right (+Y).
	AddShape(TEXT("Cylinder"), Facing, FVector(20, 0, 43), FRotator(12, 0, 0), FVector(17, 17, 80), ELook::Clothes);
	AddShape(TEXT("Cylinder"), Facing, FVector(-20, 0, 43), FRotator(-12, 0, 0), FVector(17, 17, 80), ELook::Clothes);
	AddShape(TEXT("Cylinder"), Facing, FVector(0, 0, 108), Straight, FVector(38, 30, 58), ELook::Jacket);
	AddShape(TEXT("Cylinder"), Facing, FVector(36, 0, 118), FRotator(65, 0, 0), FVector(11, 11, 58), ELook::Jacket);
	AddShape(TEXT("Cylinder"), Facing, FVector(-36, 0, 118), FRotator(-65, 0, 0), FVector(11, 11, 58), ELook::Jacket);
	AddShape(TEXT("Sphere"), Facing, FVector(0, 0, 154), Straight, FVector(27, 27, 29), ELook::Helmet);
	AddShape(TEXT("Cube"), Facing, FVector(3, 11, 155), Straight, FVector(19, 6, 9), ELook::Lens);
	Heap = AddShape(TEXT("Sphere"), Rider, FVector::ZeroVector, Straight, FVector(1, 1, 1), ELook::Snow);

	Track->SetStaticMesh(URideLook::Shape(TEXT("Cube")));
	URideLook::Paint(Track, ELook::Track);
	Spray->SetStaticMesh(URideLook::Shape(TEXT("Sphere")));
	URideLook::Paint(Spray, ELook::Spray);
	Flakes.SetNum(SprayPieces);
	TArray<FTransform> Hidden;
	Hidden.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), SprayPieces);
	Spray->AddInstances(Hidden, false, true);

	if (UMaterialInterface* PostProcess = GetDefault<URideLook>()->PostProcess.LoadSynchronous())
	{
		Camera->PostProcessSettings.AddBlendable(PostProcess, 1.0f);
	}
}

void ARiderPawn::ChooseCourse(int32 Number)
{
	CourseNumber = Number;
	Course->Build(static_cast<board::CourseId>(Number - 1));
	ResetRide();
}

void ARiderPawn::ResetRide()
{
	const board::Ground Start = Course->GetCourse()->sample(0.0, 0.0);
	Sim.reset(Start.point, board::onPlane({1, 0, 0}, Start.normal), StartSpeed);
	PreviousPosition = CameraFrom = ToUnreal(Sim.s.pos);
	LookDirection = ToUnreal(Sim.s.heading);
	Up = ToUnreal(Start.normal);
	LastTrack = PreviousPosition * ToCentimetres;
	LeanKeys = FeetKeys = TwistKeys = FKeyAxis();
	Track->ClearInstances();
	TrackIndex = 0;
	Accumulator = FallTime = RideTime = FinishTime = 0.0;
}

void ARiderPawn::ReadInput(double DeltaSeconds)
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->PlayerInput)
	{
		return;
	}
	const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (Player->WasInputKeyJustPressed(Numbers[Index]))
		{
			ChooseCourse(Index + 1);
		}
	}
	if (Player->WasInputKeyJustPressed(EKeys::R) || Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
	{
		ResetRide();
	}
	if (Player->WasInputKeyJustPressed(EKeys::G) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))
	{
		bGoofy = !bGoofy;
	}
	if (Player->WasInputKeyJustPressed(EKeys::H))
	{
		bShowBalancedLean = !bShowBalancedLean;
	}

	const auto Keys = [&](FKeyAxis& Axis, const FKey& Negative, const FKey& Positive, double Release)
	{
		if (Player->WasInputKeyJustPressed(Negative))
		{
			Axis.Press(-1);
		}
		if (Player->WasInputKeyJustPressed(Positive))
		{
			Axis.Press(1);
		}
		Axis.Update(Player->IsInputKeyDown(Negative), Player->IsInputKeyDown(Positive), DeltaSeconds, Release);
	};
	Keys(LeanKeys, EKeys::A, EKeys::D, KeyRelease);
	Keys(FeetKeys, EKeys::J, EKeys::L, KeyRelease);
	Keys(TwistKeys, EKeys::Q, EKeys::E, TwistRelease);

	// Raw values, because the engine's default dead zone would swallow small movements.
	const auto Stick = [&](const FKey& Key, double Otherwise)
	{
		constexpr double DeadZone = 0.08;
		const double Raw = Player->PlayerInput->GetRawKeyValue(Key);
		return FMath::Abs(Raw) > DeadZone ? FMath::Sign(Raw) * (FMath::Abs(Raw) - DeadZone) / (1.0 - DeadZone) : Otherwise;
	};
	const auto Trigger = [&](const FKey& Key, double Otherwise)
	{
		return FMath::Clamp(FMath::Max<double>(Otherwise, Player->PlayerInput->GetRawKeyValue(Key)), 0.0, 1.0);
	};
	RideInput.Lean = Stick(EKeys::Gamepad_LeftX, LeanKeys.Value);
	RideInput.Twist = Stick(EKeys::Gamepad_RightX, TwistKeys.Value);
	RideInput.Left = Trigger(EKeys::Gamepad_LeftTriggerAxis, -FeetKeys.Value);
	RideInput.Right = Trigger(EKeys::Gamepad_RightTriggerAxis, FeetKeys.Value);
}

void ARiderPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Course)
	{
		TActorIterator<ATestCourse> Found(GetWorld());
		if (!Found)
		{
			return;
		}
		Course = *Found;
		int32 First = 1;
		FParse::Value(FCommandLine::Get(), TEXT("course="), First);
		ChooseCourse(FMath::Clamp(First, 1, 4));
	}
	ReadInput(DeltaSeconds);

	Accumulator += FMath::Min<double>(DeltaSeconds, 0.05);
	while (Accumulator >= StepSeconds)
	{
		Accumulator -= StepSeconds;
		PreviousPosition = ToUnreal(Sim.s.pos);
		Sim.step({RideInput.Lean, RideInput.Left, RideInput.Right, RideInput.Twist}, Course->GetCourse()->sample(Sim.s.pos.x, Sim.s.pos.y), StepSeconds);
	}
	if (Sim.s.fall == board::Fall::None)
	{
		RideTime += DeltaSeconds;
		if (FinishTime == 0.0 && Sim.s.pos.x > Course->GetCourse()->length)
		{
			FinishTime = RideTime;
		}
	}
	Pose(DeltaSeconds, Accumulator / StepSeconds);
}

void ARiderPawn::Pose(double DeltaSeconds, double Blend)
{
	const board::State& State = Sim.s;
	const FVector Position = FMath::Lerp(PreviousPosition, ToUnreal(State.pos), Blend) * ToCentimetres;
	Up = FMath::Lerp(Up, ToUnreal(State.up), 1.0 - FMath::Exp(-DeltaSeconds / 0.05)).GetSafeNormal();
	SetActorLocationAndRotation(Position, FRotationMatrix::MakeFromXZ(ToUnreal(State.heading), Up).ToQuat());

	// Hips lead the board in a twist.
	Hips += (RideInput.Twist * 0.5 - Hips) * (1.0 - FMath::Exp(-DeltaSeconds / 0.08));
	Facing->SetRelativeRotation(FRotator(0.0, (bGoofy ? 180.0 : 0.0) + FMath::RadiansToDegrees(Hips), 0.0));

	// Positive roll tips toward the board's right, matching the simulation.
	Rider->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Deck->SetRelativeLocationAndRotation(FVector(0.0, 0.0, FMath::Abs(FMath::Sin(State.edge)) * 14.0), FRotator(0.0, 0.0, FMath::RadiansToDegrees(State.edge)));
	const double Wobble = FMath::Max(0.0, FMath::Min(2.0, State.strain) - 0.5) * 3.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 35.0);
	const double Crouch = FMath::Clamp((State.load / Sim.tune.gravity - 1.0) * 8.0, -5.0, 22.0); // knees soak up load
	Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -Crouch), FRotator(0.0, 0.0, FMath::RadiansToDegrees(State.lean) + (State.fall == board::Fall::None ? Wobble : 0.0)));

	// Snow heaped against the side that leads.
	const double Pile = FMath::Min(1.2, FMath::Abs(State.pile));
	Heap->SetVisibility(Pile > 0.04 && !State.airborne);
	Heap->SetRelativeLocation(FVector(0.0, FMath::Sign(State.pile) * (15.0 + Pile * 8.0), 0.0));
	Heap->SetRelativeScale3D(FVector(1.24, 0.1 + Pile * 0.32, 0.04 + Pile * 0.4));

	if (State.fall != board::Fall::None)
	{
		FallTime += DeltaSeconds;
		PoseFall(State.lean < 0.0 ? -1.0 : 1.0);
	}
	else
	{
		LeaveTrack(Position);
		Rumble();
	}
	MoveSpray(Position, DeltaSeconds);
	MoveCamera(Position, DeltaSeconds);
}

/** Each fall moves the way that balance was lost. Side is the direction the body went. */
void ARiderPawn::PoseFall(double Side)
{
	const double LeanDegrees = FMath::RadiansToDegrees(FMath::Abs(Sim.s.lean));
	switch (Sim.s.fall)
	{
	case board::Fall::WashedOut:
	{
		// The board slides out from under a rider who settles onto their hip.
		const double T = EaseOut(FallTime / 0.5);
		Body->SetRelativeRotation(FRotator(0.0, 0.0, Side * FMath::Lerp(LeanDegrees, 86.0, T)));
		Deck->AddRelativeLocation(FVector(0.0, -Side * 35.0 * T, 0.0));
		Body->SetRelativeLocation(FVector(0.0, -Side * 25.0 * T, 8.0 * T));
		return;
	}
	case board::Fall::OverEdged:
	{
		// The edge holds, so board and body go over it together in one full roll.
		const double T = FMath::Clamp(FallTime / 0.9, 0.0, 1.0);
		Rider->SetRelativeLocationAndRotation(FVector(0.0, Side * 120.0 * T, 110.0 * FMath::Sin(UE_DOUBLE_PI * T)), FRotator(0.0, 0.0, Side * 360.0 * T));
		Body->SetRelativeRotation(FRotator(0.0, 0.0, Side * FMath::Lerp(LeanDegrees, 88.0, T)));
		return;
	}
	case board::Fall::CaughtEdge:
	{
		// The board stops dead and the body is slapped flat, kicking the tail up.
		const double Slam = FMath::Clamp(FallTime / 0.08, 0.0, 1.0);
		const double Kick = FMath::Exp(-FallTime * 5.0) * FMath::Abs(FMath::Sin(FallTime * 14.0));
		Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, 6.0 + 18.0 * Kick), FRotator(0.0, 0.0, Side * FMath::Lerp(LeanDegrees, 90.0, Slam)));
		Deck->AddLocalRotation(FRotator(0.0, 0.0, Side * 55.0 * Kick));
		return;
	}
	case board::Fall::Crumpled:
		// The legs fold and the rider drops onto the board.
		Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -45.0 * EaseOut(FallTime / 0.2)), FRotator(0.0, 0.0, Side * FMath::Lerp(LeanDegrees, 70.0, EaseOut((FallTime - 0.15) / 0.5))));
		return;
	case board::Fall::Collided:
		// The board stops and the body carries on over the front of it.
		Body->SetRelativeRotation(FRotator(-85.0 * Sim.s.travel * EaseOut(FallTime / 0.3), 0.0, Side * LeanDegrees));
		return;
	default:
		return;
	}
}

void ARiderPawn::LeaveTrack(const FVector& Position)
{
	constexpr double Spacing = 20.0;
	const FVector Moved = Position - LastTrack;
	if (Moved.SizeSquared() < Spacing * Spacing)
	{
		return;
	}
	const FVector From = LastTrack;
	LastTrack = Position;
	if (Sim.s.airborne || Course->GetCourse()->surfaceAt(Sim.s.pos.x, Sim.s.pos.y).hold <= 0.0)
	{
		return; // nothing soft to mark
	}
	// Narrow when the edge carves, wide when the board skids.
	const double TrackWidth = 10.0 + FMath::Min(120.0, FMath::Abs(Sim.s.slip) * 50.0);
	const FTransform Piece(FRotationMatrix::MakeFromXZ(Moved, Up).ToQuat(), (Position + From) / 2.0, FVector(Moved.Size() + 2.0, TrackWidth, 3.0) / 100.0);
	if (Track->GetInstanceCount() < TrackPieces)
	{
		Track->AddInstance(Piece, true);
	}
	else
	{
		Track->UpdateInstanceTransform(TrackIndex, Piece, true, true, true);
		TrackIndex = (TrackIndex + 1) % TrackPieces;
	}
}

/** Snow thrown up by an edge, more of it the harder the board scrapes. */
void ARiderPawn::MoveSpray(const FVector& Position, double DeltaSeconds)
{
	const board::State& State = Sim.s;
	const bool bSoft = !State.airborne && Course->GetCourse()->surfaceAt(State.pos.x, State.pos.y).hold > 0.0;
	const double Speed = board::length(State.vel);
	const double Rate = !bSoft ? 0.0 : State.fall != board::Fall::None ? Speed * 1.5
		: FMath::Min(8.0, Speed * FMath::Abs(FMath::Sin(State.edge)) * 0.8 + FMath::Abs(State.slip) * 2.0);
	const FVector Forward = GetActorForwardVector(), Right = GetActorRightVector();
	const double Side = State.edge < 0.0 ? -1.0 : 1.0;
	for (double Left = Rate * DeltaSeconds * 60.0 + FMath::FRand(); Left > 1.0; Left -= 1.0)
	{
		FFlake& Flake = Flakes[NextFlake];
		NextFlake = (NextFlake + 1) % SprayPieces;
		Flake.Position = Position + Forward * FMath::FRandRange(-60.0, 60.0) + Right * Side * 12.0;
		Flake.Velocity = Right * -Side * FMath::FRandRange(50.0, 250.0) + Up * FMath::FRandRange(50.0, 200.0);
		Flake.Life = 0.7;
	}
	TArray<FTransform> Places;
	Places.Reserve(SprayPieces);
	for (FFlake& Flake : Flakes)
	{
		Flake.Life -= DeltaSeconds;
		Flake.Velocity.Z -= 600.0 * DeltaSeconds;
		Flake.Position += Flake.Velocity * DeltaSeconds;
		Places.Emplace(FQuat::Identity, Flake.Life > 0.0 ? Flake.Position : Position, FVector(Flake.Life > 0.0 ? 0.05 : 0.0));
	}
	Spray->BatchUpdateInstancesTransforms(0, Places, true, true, true);
}

/** Follows where the rider is going, not where the board points, so a stop keeps the hill in view. */
void ARiderPawn::MoveCamera(const FVector& Position, double DeltaSeconds)
{
	const FVector Moved = ToUnreal(Sim.s.pos) - CameraFrom;
	CameraFrom = ToUnreal(Sim.s.pos);
	if (Sim.s.fall == board::Fall::None && board::length(Sim.s.vel) > 1.0 && !Moved.IsNearlyZero(1e-4))
	{
		LookDirection = FMath::Lerp(LookDirection, Moved.GetSafeNormal(), 1.0 - FMath::Exp(-DeltaSeconds / 0.45)).GetSafeNormal();
	}
	FVector Eye = Position - LookDirection * 460.0 + FVector::UpVector * 220.0;
	Eye.Z = FMath::Max(Eye.Z, (Course->GetCourse()->hill(Eye.X / ToCentimetres, Eye.Y / ToCentimetres) + 0.9) * ToCentimetres); // stay out of the banks
	if (Sim.s.fall == board::Fall::CaughtEdge)
	{
		Eye.Z += 22.0 * FMath::Exp(-FallTime * 7.0) * FMath::Sin(FallTime * 60.0);
	}
	const FVector Target = Position + LookDirection * 100.0 + FVector::UpVector * 10.0;
	Camera->SetWorldLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Target - Eye, FVector::UpVector).ToQuat());
}

void ARiderPawn::Rumble()
{
	APlayerController* Player = Cast<APlayerController>(GetController());
	RumbleWait -= GetWorld()->GetDeltaSeconds();
	if (!Player || RumbleWait > 0.0 || Sim.s.strain < 0.6)
	{
		return;
	}
	RumbleWait = 0.1;
	const bool bHard = Sim.s.catching;
	const float Strength = bHard ? 1.0f : static_cast<float>(FMath::Min(1.0, Sim.s.strain - 0.4));
	Player->PlayDynamicForceFeedback(Strength, 0.12f, bHard, true, bHard, true, EDynamicForceFeedbackAction::Start);
}
