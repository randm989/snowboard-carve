#include "RideHUD.h"

#include "Courses.h"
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
	const FLinearColor Ink(0.012f, 0.010f, 0.009f), Track(0.36f, 0.31f, 0.24f, 0.7f), Weight(0.47f, 0.06f, 0.025f), Ideal(0.09f, 0.14f, 0.08f), Panel(0.79f, 0.71f, 0.57f, 0.75f); // ink, paper and the scarf
	const float S = FMath::Max(1.0f, Canvas->SizeY / 720.0f); // grows with the window
	const float W = 460.0f * S, H = 14.0f * S, X = (Canvas->SizeX - W) / 2.0f, Y = Canvas->SizeY - 170.0f * S;

	// Dark words on a pale panel, readable over snow, sky and trees alike.
	const auto Label = [&](const FString& Words, float LabelX, float LabelY, float Size = 1.0f, bool bCentred = false)
	{
		float TextW = 0.0f, TextH = 0.0f;
		GetTextSize(Words, TextW, TextH, nullptr, Size * S);
		const float Left = bCentred ? LabelX - TextW / 2.0f : LabelX;
		DrawRect(Panel, Left - 5.0f * S, LabelY - S, TextW + 10.0f * S, TextH + 2.0f * S);
		DrawText(Words, Ink, Left, LabelY, nullptr, Size * S);
	};

	// Lean is drawn as seen in the direction of travel, like the stick.
	const auto Mark = [&](double Value, const FLinearColor& Color)
	{
		DrawRect(Color, X + W * (0.5f + 0.5f * static_cast<float>(FMath::Clamp(Value, -1.0, 1.0))) - 3.0f * S, Y - 4.0f * S, 6.0f * S, H + 8.0f * S);
	};
	const double Scale = State.travel / Rider->GetMaxLean();
	DrawRect(Track, X, Y, W, H);
	if (Rider->bShowBalancedLean)
	{
		Mark(State.balancedLean * Scale, Ideal);
	}
	Mark(State.lean * Scale, Ink);

	const float FeetY = Y + 48.0f * S, Half = W / 2.0f - 2.0f * S, RightX = X + Half + 4.0f * S;
	DrawRect(Track, X, FeetY, Half, H);
	DrawRect(Track, RightX, FeetY, Half, H);
	const float Left = static_cast<float>(Input.Left) * Half, Right = static_cast<float>(Input.Right) * Half;
	DrawRect(Weight, X + Half - Left, FeetY, Left, H);
	DrawRect(Weight, RightX, FeetY, Right, H);
	Label(Rider->bGoofy ? TEXT("Toes") : TEXT("Heels"), X, FeetY - 20.0f * S);
	Label(Rider->bGoofy ? TEXT("Heels") : TEXT("Toes"), RightX, FeetY - 20.0f * S);

	const float Strain = static_cast<float>(FMath::Min(1.0, State.strain));
	DrawRect(Track, X, FeetY + 30.0f * S, W, 6.0f * S);
	DrawRect(FMath::Lerp(Ideal, Weight, Strain), X, FeetY + 30.0f * S, W * Strain, 6.0f * S);

	const float TwistY = FeetY + 48.0f * S, Turned = static_cast<float>(FMath::Clamp(Input.Twist, -1.0, 1.0)) * W / 2.0f;
	DrawRect(Track, X, TwistY, W, 8.0f * S);
	DrawRect(Ink, X + W / 2.0f + FMath::Min(0.0f, Turned), TwistY, FMath::Abs(Turned), 8.0f * S);
	Label(TEXT("Twist"), X, TwistY + 10.0f * S);

	if (!State.airborne && board::length(State.vel) > 0.6)
	{
		const TCHAR* Edge = State.skid > 0.5 ? TEXT(", skidding") : State.skid > 0.05 ? TEXT(", breaking loose") : TEXT("");
		const TCHAR* Snow = FMath::Abs(State.pile) > 0.4 ? TEXT(", snow piling up") : TEXT("");
		Label(FString::Printf(TEXT("%.0f deg slip%s%s"), FMath::RadiansToDegrees(State.slipAngle), Edge, Snow), RightX, Y - 28.0f * S);
	}
	const FString Name = UTF8_TO_TCHAR(board::levelOf(static_cast<board::CourseId>(Rider->GetCourseNumber() - 1)).name);
	const bool bFinished = Rider->GetFinishTime() > 0.0;
	Label(FString::Printf(TEXT("%s   %s%.1f s"), *Name, bFinished ? TEXT("finished in ") : TEXT(""), bFinished ? Rider->GetFinishTime() : Rider->GetRideTime()), 20.0f * S, 44.0f * S);

	Label(FString::Printf(TEXT("%.0f km/h%s"), board::length(State.vel) * 3.6, State.travel < 0 ? TEXT("  switch") : TEXT("")), X, Y - 28.0f * S);
	Label(TEXT("1-9, 0, - course   = mountain   A/D lean   J/L feet   Q/E twist   F save spot   Space back to it   R from the top   G stance   T on twos   M mute   H balance marker"), 20.0f * S, 20.0f * S);

	if (Rider->HasDualSense())
	{
		Label(TEXT("PS5 controller   left stick lean   L2/R2 feet   right stick twist   Square save spot   Cross back to it   D-pad up from the top   Triangle stance"), 20.0f * S, 68.0f * S);
	}

	if (const double Shown = Rider->GetSpots().strength(); Shown > 0.0)
	{
		const FString Words = UTF8_TO_TCHAR(Rider->GetSpots().line().c_str());
		float TextW = 0.0f, TextH = 0.0f;
		GetTextSize(Words, TextW, TextH, nullptr, S);
		DrawText(Words, Ink.CopyWithNewOpacity(static_cast<float>(Shown)), (Canvas->SizeX - TextW) / 2.0f, Canvas->SizeY * 0.68f, nullptr, S);
	}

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
		Label(Reason, Canvas->SizeX / 2.0f, Canvas->SizeY * 0.2f, 1.5f, true);
	}
}
