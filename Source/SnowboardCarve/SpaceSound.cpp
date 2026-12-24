#include "SpaceSound.h"

void FSubmixEffectSpace::Init(const FSoundEffectSubmixInitData& InitData)
{
	Effect.prepare(InitData.SampleRate);
}

void FSubmixEffectSpace::OnPresetChanged()
{
	GET_EFFECT_SETTINGS(SubmixEffectSpace);
	Effect.set(Settings.Now);
}

void FSubmixEffectSpace::OnProcessAudio(const FSoundEffectSubmixInputData& In, FSoundEffectSubmixOutputData& Out)
{
	const int32 Frames = In.NumFrames, From = In.NumChannels, To = Out.NumChannels;
	if (From < 1 || To < 1)
	{
		return;
	}
	const float* Heard = In.AudioBuffer->GetData();
	float* Answer = Out.AudioBuffer->GetData();
	Mono.SetNumUninitialized(Frames, EAllowShrinking::No);
	Left.Reset();
	Left.SetNumZeroed(Frames);
	Right.Reset();
	Right.SetNumZeroed(Frames);
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		// The front left and right speakers.
		Mono[Frame] = From > 1 ? 0.5f * (Heard[Frame * From] + Heard[Frame * From + 1]) : Heard[Frame];
	}
	Effect.process(Mono.GetData(), Left.GetData(), Right.GetData(), Frames);
	FMemory::Memzero(Answer, sizeof(float) * Frames * To);
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		if (To > 1)
		{
			Answer[Frame * To] = Left[Frame];
			Answer[Frame * To + 1] = Right[Frame];
		}
		else
		{
			Answer[Frame] = 0.5f * (Left[Frame] + Right[Frame]);
		}
	}
}

void USubmixEffectSpacePreset::Follow(const board::Space& Space)
{
	Settings.Now = board::SpaceEffect::settingOf(Space);
	UpdateSettings(Settings);
}
