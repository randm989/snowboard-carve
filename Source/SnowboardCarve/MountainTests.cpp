#include "Courses.h"
#include "Misc/AutomationTest.h"
#include "MountainStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMountainTest, "SnowboardCarve.MountainLoads", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FMountainTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Mountain file is read"), LoadMountain()))
	{
		return false;
	}
	const board::Mountain& Mountain = board::theMountain();
	for (int32 Count = 0; Count < 1; ++Count) { for (int32 Count = 0; Count < 1; ++Count) { UE_LOG(LogTemp, Log, TEXT("%d"), Count); } }
	TestTrue(TEXT("It has trails"), !Mountain.trails.empty());
	TestTrue(TEXT("It has worn snow"), Mountain.wear.tileCount() > 0);
	TestTrue(TEXT("It has a forest"), Mountain.treeCount() > 10000);
	TestEqual(TEXT("It starts at height 0"), Mountain.bare(0.0, 0.0), 0.0, 0.01);
	const board::Course Course(board::CourseId::Mountain);
	TestEqual(TEXT("The course is on it"), Course.hill(500.0, 100.0), Mountain.hill(500.0, 100.0), 1e-9);
	return true;
}

#endif
