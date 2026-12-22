#include "RiderPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Shapes.h"

namespace
{
	constexpr double StepSeconds = 1.0 / 120.0;
	constexpr double ToCentimetres = 100.0;
	constexpr int32 TrackPieces = 1500;

	FVector ToUnreal(const board::Vec3& V) { return FVector(V.x, V.y, V.z); }
	board::Vec3 ToSim(const FVector& V) { return {V.X, V.Y, V.Z}; }
	double EaseOut(double T) { return 1.0 - FMath::Square(1.0 - FMath::Clamp(T, 0.0, 1.0)); }
}

void FKeyAxis::Update(bool bNegative, bool bPositive, double DeltaSeconds, double TapSize, double Release)
{
	constexpr double HoldAfter = 0.1, Ramp = 1.6, Cross = 5.0;
	const int32 Direction = (bPositive ? 1 : 0) - (bNegative ? 1 : 0);
	if (Direction != LastDirection)
	{
		LastDirection = Direction;
		Held = 0.0;
		Value += Direction * TapSize;
	}
	if (Direction != 0)
	{
		Held += DeltaSeconds;
		if (Held > HoldAfter)
		{
			Value += Direction * (Value * Direction < 0.0 ? Cross : Ramp) * DeltaSeconds; // changing sides is quick
		}
	}
	else
	{
		// Easing faster from higher up lets a steady tapping rhythm settle at a steady level.
		Value *= FMath::Exp(-Release * DeltaSeconds);
		if (FMath::Abs(Value) < 0.01)
		{
			Value = 0.0;
		}
	}
	Value = FMath::Clamp(Value, -1.0, 1.0);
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

	Track = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Track"));
	Track->SetupAttachment(RootComponent);
	Track->SetUsingAbsoluteLocation(true);
	Track->SetUsingAbsoluteRotation(true);
	Track->SetUsingAbsoluteScale(true);
	Track->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Track->SetCastShadow(false);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(80.0f);
	// Snow should read as white, which automatic exposure would otherwise pull to grey.
	Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
	Camera->PostProcessSettings.AutoExposureBias = 1.0f;
}

UStaticMeshComponent* ARiderPawn::AddShape(const TCHAR* Name, USceneComponent* Parent)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetStaticMesh(Shapes::Load(Name));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetupAttachment(Parent);
	Mesh->RegisterComponent();
	Parts.Add(Mesh);
	return Mesh;
}

void ARiderPawn::BeginPlay()
{
	Super::BeginPlay();

	const auto Add = [this](const TCHAR* Shape, USceneComponent* Parent, const FVector& Location, const FRotator& Rotation, const FVector& Size, const FLinearColor& Color)
	{
		UStaticMeshComponent* Mesh = AddShape(Shape, Parent);
		Mesh->SetRelativeLocationAndRotation(Location, Rotation);
		Mesh->SetRelativeScale3D(Size / 100.0);
		Shapes::Paint(Mesh, Color);
	};
	const FLinearColor BoardColor(0.75f, 0.09f, 0.03f), Pants(0.02f, 0.04f, 0.09f), Jacket(0.85f, 0.4f, 0.03f), Helmet(0.01f, 0.01f, 0.02f), Lens(0.1f, 0.6f, 0.9f);

	Add(TEXT("Cube"), Deck, FVector(0, 0, 1.5), FRotator::ZeroRotator, FVector(124, 28, 1.6), BoardColor);
	Add(TEXT("Cylinder"), Deck, FVector(62, 0, 1.5), FRotator::ZeroRotator, FVector(28, 28, 1.6), BoardColor);
	Add(TEXT("Cylinder"), Deck, FVector(-62, 0, 1.5), FRotator::ZeroRotator, FVector(28, 28, 1.6), BoardColor);
	// A regular rider's toes, chest and eyes point to the board's right (+Y).
	Add(TEXT("Cylinder"), Facing, FVector(20, 0, 43), FRotator(12, 0, 0), FVector(17, 17, 80), Pants);
	Add(TEXT("Cylinder"), Facing, FVector(-20, 0, 43), FRotator(-12, 0, 0), FVector(17, 17, 80), Pants);
	Add(TEXT("Cylinder"), Facing, FVector(0, 0, 108), FRotator::ZeroRotator, FVector(38, 30, 58), Jacket);
	Add(TEXT("Cylinder"), Facing, FVector(36, 0, 118), FRotator(65, 0, 0), FVector(11, 11, 58), Jacket);
	Add(TEXT("Cylinder"), Facing, FVector(-36, 0, 118), FRotator(-65, 0, 0), FVector(11, 11, 58), Jacket);
	Add(TEXT("Sphere"), Facing, FVector(0, 0, 154), FRotator::ZeroRotator, FVector(27, 27, 29), Helmet);
	Add(TEXT("Cube"), Facing, FVector(3, 11, 155), FRotator::ZeroRotator, FVector(19, 6, 9), Lens);

	Track->SetStaticMesh(Shapes::Load(TEXT("Cube")));
	Shapes::Paint(Track, FLinearColor(0.42f, 0.55f, 0.78f));
}

bool ARiderPawn::FindGround(const FVector& Near, const FVector& Up, board::Ground& Out) const
{
	FHitResult Hit;
	const FVector Centre = Near * ToCentimetres;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Centre + Up * 200.0, Centre - Up * 200.0, ECC_Visibility))
	{
		return false;
	}
	Out.normal = ToSim(Hit.ImpactNormal);
	Out.point = ToSim(Hit.ImpactPoint / ToCentimetres);
	return true;
}

void ARiderPawn::ResetRide()
{
	if (!FindGround(FVector::ZeroVector, FVector::UpVector, Ground))
	{
		return;
	}
	const FVector Down = FVector::VectorPlaneProject(FVector::ForwardVector, ToUnreal(Ground.normal)).GetSafeNormal();
	Sim.reset(Ground.point, ToSim(Down), StartSpeed);
	PreviousPosition = ToUnreal(Sim.s.pos);
	LookDirection = Down;
	LastTrack = PreviousPosition * ToCentimetres;
	LeanKeys = FKeyAxis();
	FeetKeys = FKeyAxis();
	Track->ClearInstances();
	TrackIndex = 0;
	Accumulator = 0.0;
	FallTime = 0.0;
	bStarted = true;
}

void ARiderPawn::ReadInput(double DeltaSeconds)
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->PlayerInput)
	{
		return;
	}
	if (Player->WasInputKeyJustPressed(EKeys::R) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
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

	LeanKeys.Update(Player->IsInputKeyDown(EKeys::A), Player->IsInputKeyDown(EKeys::D), DeltaSeconds, TapSize, KeyRelease);
	FeetKeys.Update(Player->IsInputKeyDown(EKeys::J), Player->IsInputKeyDown(EKeys::L), DeltaSeconds, TapSize, KeyRelease);

	// Raw values, because the engine's default dead zone would swallow small movements.
	constexpr double DeadZone = 0.08;
	const double Stick = Player->PlayerInput->GetRawKeyValue(EKeys::Gamepad_LeftX);
	const double StickLean = FMath::Abs(Stick) > DeadZone ? FMath::Sign(Stick) * (FMath::Abs(Stick) - DeadZone) / (1.0 - DeadZone) : 0.0;
	RideInput.Lean = StickLean != 0.0 ? StickLean : LeanKeys.Value;
	RideInput.Left = FMath::Max<double>(-FeetKeys.Value, Player->PlayerInput->GetRawKeyValue(EKeys::Gamepad_LeftTriggerAxis));
	RideInput.Right = FMath::Max<double>(FeetKeys.Value, Player->PlayerInput->GetRawKeyValue(EKeys::Gamepad_RightTriggerAxis));
	RideInput.Left = FMath::Clamp(RideInput.Left, 0.0, 1.0);
	RideInput.Right = FMath::Clamp(RideInput.Right, 0.0, 1.0);
}

void ARiderPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted)
	{
		ResetRide();
		if (!bStarted)
		{
			return;
		}
	}
	ReadInput(DeltaSeconds);
	Sim.tune.balance = Forgiveness;
	Sim.tune.catchGrip = CatchBite;
	Sim.tune.sidecut = Sidecut;

	Accumulator += FMath::Min<double>(DeltaSeconds, 0.1);
	while (Accumulator >= StepSeconds)
	{
		Accumulator -= StepSeconds;
		PreviousPosition = ToUnreal(Sim.s.pos);
		if (!FindGround(PreviousPosition, ToUnreal(Ground.normal), Ground))
		{
			ResetRide(); // ran off the end of the slope
			break;
		}
		Sim.step({RideInput.Lean, RideInput.Left, RideInput.Right}, Ground, StepSeconds);
	}
	Pose(DeltaSeconds, Accumulator / StepSeconds);
}

void ARiderPawn::Pose(double DeltaSeconds, double Blend)
{
	const board::State& State = Sim.s;
	const FVector Position = FMath::Lerp(PreviousPosition, ToUnreal(State.pos), Blend) * ToCentimetres;
	const FQuat Orientation = FRotationMatrix::MakeFromXZ(ToUnreal(State.heading), ToUnreal(Ground.normal)).ToQuat();
	SetActorLocationAndRotation(Position, Orientation);
	Facing->SetRelativeRotation(FRotator(0.0, bGoofy ? 180.0 : 0.0, 0.0));

	// Positive roll tips toward the board's right, matching the simulation.
	Rider->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Deck->SetRelativeLocationAndRotation(FVector(0.0, 0.0, FMath::Abs(FMath::Sin(State.edge)) * 14.0), FRotator(0.0, 0.0, FMath::RadiansToDegrees(State.edge)));
	const double Wobble = FMath::Max(0.0, State.strain - 0.5) * 3.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 35.0);
	Body->SetRelativeRotation(FRotator(0.0, 0.0, FMath::RadiansToDegrees(State.lean) + (State.fall == board::Fall::None ? Wobble : 0.0)));

	if (State.fall != board::Fall::None)
	{
		FallTime += DeltaSeconds;
		PoseFall(State.lean < 0.0 ? -1.0 : 1.0);
	}
	else
	{
		LeaveTrack(Position, Orientation);
		Rumble();
	}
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
	default:
		return;
	}
}

void ARiderPawn::LeaveTrack(const FVector& Position, const FQuat& Orientation)
{
	constexpr double Spacing = 20.0;
	const FVector Moved = Position - LastTrack;
	if (Moved.SizeSquared() < Spacing * Spacing)
	{
		return;
	}
	// Narrow when the edge carves, wide when the board skids.
	const double TrackWidth = 6.0 + FMath::Min(110.0, FMath::Abs(Sim.s.slip) * 45.0);
	const FQuat Along = FRotationMatrix::MakeFromXZ(Moved, Orientation.GetUpVector()).ToQuat();
	const FTransform Piece(Along, (Position + LastTrack) / 2.0, FVector(Moved.Size() + 2.0, TrackWidth, 3.0) / 100.0);
	if (Track->GetInstanceCount() < TrackPieces)
	{
		Track->AddInstance(Piece, true);
	}
	else
	{
		Track->UpdateInstanceTransform(TrackIndex, Piece, true, true, true);
		TrackIndex = (TrackIndex + 1) % TrackPieces;
	}
	LastTrack = Position;
}

void ARiderPawn::MoveCamera(const FVector& Position, double DeltaSeconds)
{
	const FVector Up = ToUnreal(Ground.normal);
	if (Sim.s.fall == board::Fall::None)
	{
		const FVector Travel = ToUnreal(Sim.s.heading) * Sim.s.travel;
		LookDirection = FMath::Lerp(LookDirection, Travel, 1.0 - FMath::Exp(-DeltaSeconds / 0.45)).GetSafeNormal();
		if (LookDirection.IsNearlyZero())
		{
			LookDirection = Travel;
		}
	}
	FVector Eye = Position - LookDirection * 460.0 + Up * 210.0;
	if (Sim.s.fall == board::Fall::CaughtEdge)
	{
		Eye += Up * 22.0 * FMath::Exp(-FallTime * 7.0) * FMath::Sin(FallTime * 60.0);
	}
	const FVector Target = Position + LookDirection * 100.0 + Up * 40.0;
	Camera->SetWorldLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Target - Eye, Up).ToQuat());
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
