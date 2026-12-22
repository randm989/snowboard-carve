#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"
#include "KeyAxis.h"
#include "Misc/AutomationTest.h"
#include "RideLook.h"
#include "RiderPose.h"
#include "rides.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardRidesTest, "SnowboardCarve.RidesMatchBrowserPage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FBoardRidesTest::RunTest(const FString& Parameters)
{
	for (const board::Ride& Ride : board::rides)
	{
		const board::BoardSim Sim = board::play(Ride);
		const FString Name(Ride.name);
		TestTrue(Name + TEXT(": ends in the same place"), FMath::IsNearlyEqual(Sim.s.pos.x, Ride.endX, 0.05) && FMath::IsNearlyEqual(Sim.s.pos.y, Ride.endY, 0.05));
		TestTrue(Name + TEXT(": ends at the same speed"), FMath::IsNearlyEqual(board::length(Sim.s.vel), Ride.speed, 0.05));
		TestEqual(Name + TEXT(": ends in the same kind of fall"), static_cast<int32>(Sim.s.fall), static_cast<int32>(Ride.fall));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKeyAxisTest, "SnowboardCarve.KeysMatchBrowserPage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FKeyAxisTest::RunTest(const FString& Parameters)
{
	constexpr double Frame = 1.0 / 60.0;
	FKeyAxis Tap;
	Tap.Press(1);
	TestEqual(TEXT("One tap"), Tap.Value, 0.1, 1e-9);

	FKeyAxis Hold;
	Hold.Press(1);
	int32 Frames = 0;
	while (Hold.Value < 1.0 && Frames < 600)
	{
		Hold.Update(false, true, Frame, 1.2);
		++Frames;
	}
	TestEqual(TEXT("Seconds held to reach full"), Frames * Frame, 2.0 / 3.0, 0.02);

	FKeyAxis Release;
	Release.Value = 0.5;
	for (int32 Index = 0; Index < 60; ++Index)
	{
		Release.Update(false, false, Frame, 1.2);
	}
	TestEqual(TEXT("Half, one second after letting go"), Release.Value, 0.5 * FMath::Exp(-1.2), 1e-6);
	return true;
}

/** An import that is turned, mirrored or the wrong size puts bones somewhere RiderPose.h does not expect. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiderModelTest, "SnowboardCarve.RiderModelMatchesPose", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRiderModelTest::RunTest(const FString& Parameters)
{
	const USkeletalMesh* Model = GetDefault<URideLook>()->Rider.LoadSynchronous();
	if (!TestNotNull(TEXT("Rider model"), Model))
	{
		return false;
	}
	const FReferenceSkeleton& Skeleton = Model->GetRefSkeleton();
	for (const rider::BoneInfo& Bone : rider::bones)
	{
		const int32 Index = Skeleton.FindBoneIndex(Bone.name);
		if (TestTrue(FString(Bone.name) + TEXT(" exists"), Index != INDEX_NONE))
		{
			const FTransform Placed = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index);
			TestEqual(FString(Bone.name) + TEXT(" is in place"), Placed.GetLocation(), FVector(Bone.rest.x, Bone.rest.y, Bone.rest.z) * 100.0, 0.5f);
			TestEqual(FString(Bone.name) + TEXT(" has no scale"), Placed.GetScale3D(), FVector::OneVector, 0.001f);
		}
	}
	return true;
}

#endif
