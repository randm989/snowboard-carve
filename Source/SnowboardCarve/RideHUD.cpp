#include "RideHUD.h"

#include "Engine/Canvas.h"
#include "RiderPawn.h"

void ARideHUD::DrawHUD()
{
	Super::DrawHUD();
	const ARiderPawn* Rider = Cast<ARiderPawn>(GetOwningPawn());
	if (!Rider || !Canvas)
	{
		return;
	}

	const board::State& State = Rider->GetState();
	const FRideInput& Input = Rider->GetRideInput();
	const FLinearColor Ink(0.02f, 0.04f, 0.08f, 1.0f), Track(0.8f, 0.87f, 0.95f, 0.75f), Weight(0.9f, 0.2f, 0.06f), Ideal(0.05f, 0.5f, 0.2f);
	const float W = 460.0f, H = 14.0f, X = (Canvas->SizeX - W) / 2.0f, Y = Canvas->SizeY - 170.0f;

	// Lean is drawn as seen in the direction of travel, like the stick.
	const auto Mark = [&](double Value, const FLinearColor& Color)
	{
		DrawRect(Color, X + W * (0.5f + 0.5f * static_cast<float>(FMath::Clamp(Value, -1.0, 1.0))) - 3.0f, Y - 4.0f, 6.0f, H + 8.0f);
	};
	const double Scale = State.travel / Rider->GetMaxLean();
	DrawRect(Track, X, Y, W, H);
	if (Rider->bShowBalancedLean)
	{
		Mark(State.balancedLean * Scale, Ideal);
	}
	Mark(State.lean * Scale, Ink);

	const float FeetY = Y + 48.0f, Half = W / 2.0f - 2.0f;
	DrawRect(Track, X, FeetY, Half, H);
	DrawRect(Track, X + Half + 4.0f, FeetY, Half, H);
	const float Left = static_cast<float>(Input.Left) * Half, Right = static_cast<float>(Input.Right) * Half;
	DrawRect(Weight, X + Half - Left, FeetY, Left, H);
	DrawRect(Weight, X + Half + 4.0f, FeetY, Right, H);
	DrawText(Rider->bGoofy ? TEXT("Toes") : TEXT("Heels"), Ink, X, FeetY - 20.0f);
	DrawText(Rider->bGoofy ? TEXT("Heels") : TEXT("Toes"), Ink, X + Half + 4.0f, FeetY - 20.0f);

	const float Strain = static_cast<float>(FMath::Min(1.0, State.strain));
	DrawRect(Track, X, FeetY + 30.0f, W, 6.0f);
	DrawRect(FMath::Lerp(Ideal, Weight, Strain), X, FeetY + 30.0f, W * Strain, 6.0f);

	const float TwistY = FeetY + 48.0f, Turned = static_cast<float>(FMath::Clamp(Input.Twist, -1.0, 1.0)) * W / 2.0f;
	DrawRect(Track, X, TwistY, W, 8.0f);
	DrawRect(Ink, X + W / 2.0f + FMath::Min(0.0f, Turned), TwistY, FMath::Abs(Turned), 8.0f);
	DrawText(TEXT("Twist"), Ink, X, TwistY + 10.0f);

	if (!State.airborne && board::length(State.vel) > 0.6)
	{
		const TCHAR* Edge = State.skid > 0.5 ? TEXT(", skidding") : State.skid > 0.05 ? TEXT(", breaking loose") : TEXT("");
		const TCHAR* Snow = FMath::Abs(State.pile) > 0.4 ? TEXT(", snow piling up") : TEXT("");
		DrawText(FString::Printf(TEXT("%.0f deg slip%s%s"), FMath::RadiansToDegrees(State.slipAngle), Edge, Snow), Ink, X + Half + 4.0f, Y - 28.0f);
	}
	const TCHAR* Courses[] = {TEXT(""), TEXT("Bunny hill"), TEXT("Park"), TEXT("Tree run"), TEXT("Boarder cross")};
	const bool bFinished = Rider->GetFinishTime() > 0.0;
	DrawText(FString::Printf(TEXT("%s   %s%.1f s"), Courses[Rider->GetCourseNumber()], bFinished ? TEXT("finished in ") : TEXT(""), bFinished ? Rider->GetFinishTime() : Rider->GetRideTime()), Ink, 20.0f, 44.0f);

	DrawText(FString::Printf(TEXT("%.0f km/h%s"), board::length(State.vel) * 3.6, State.travel < 0 ? TEXT("  switch") : TEXT("")), Ink, X, Y - 28.0f);
	DrawText(TEXT("1-4 course   A/D lean   J/L feet   Q/E twist   R restart   G stance   H balance marker"), Ink, 20.0f, 20.0f);

	const TCHAR* Reason = nullptr;
	switch (State.fall)
	{
	case board::Fall::WashedOut: Reason = TEXT("Washed out: more lean than your edge could hold"); break;
	case board::Fall::OverEdged: Reason = TEXT("Threw yourself over: more edge than your lean could match"); break;
	case board::Fall::CaughtEdge: Reason = TEXT("Caught an edge: the leading edge dug in while you slid sideways"); break;
	case board::Fall::Crumpled: Reason = TEXT("Landed too hard: your legs could not soak up the drop"); break;
	case board::Fall::Collided: Reason = TEXT("Hit something solid"); break;
	default: break;
	}
	if (Reason)
	{
		float TextW = 0.0f, TextH = 0.0f;
		GetTextSize(Reason, TextW, TextH, nullptr, 1.5f);
		DrawText(Reason, Ink, (Canvas->SizeX - TextW) / 2.0f, Canvas->SizeY * 0.2f, nullptr, 1.5f);
	}
}
