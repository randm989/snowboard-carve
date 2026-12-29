// Makes a clip on a real Windows, as the game does but with a drawn picture and a tone, for clip-check.ps1 to look at.
//   clip-check <out.mp4> [hardware]
#include "../Source/SnowboardCarve/ClipWindows.h"
#include <cstdio>

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		return 2;
	}
	const std::string Asked = Words[1];
	const std::wstring File(Asked.begin(), Asked.end());
	constexpr int Width = 1600, Height = 900, Pitch = Width * 4 + 256; // rows with room at their end, as graphics chips have them
	constexpr double Runs = 9.0, Keeps = 5.0;
	double Said = -2.0;
	{
		clipwindows::Recorder Recorder(Count > 2);
		Recorder.setKeep(static_cast<clips::Time>(Keeps * clips::second));
		std::vector<uint8_t> Pixels(static_cast<size_t>(Pitch) * Height);
		const auto Began = std::chrono::steady_clock::now();
		const auto Now = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - Began).count(); };
		int64_t Heard = 0;
		int Pictures = 0;
		bool bSlowed = false;
		Recorder.setMost(15); // as in a split screen, which then ends
		std::vector<float> Tone(1024 * 2);
		while (Now() < Runs)
		{
			const double At = Now();
			while (Heard < static_cast<int64_t>(At * 48000))
			{
				for (int Index = 0; Index < 1024; ++Index)
				{
					const double Time = static_cast<double>(Heard + Index) / 48000;
					Tone[static_cast<size_t>(Index) * 2] = Tone[static_cast<size_t>(Index) * 2 + 1] = std::fmod(Time, 1.0) < 0.1 ? static_cast<float>(0.5 * std::sin(Time * 6.283185 * 880)) : 0.0f; // a beep on every second
				}
				Recorder.sound(static_cast<clips::Time>(static_cast<double>(Heard) / 48000 * clips::second), clips::stereo(Tone.data(), 1024, 2), 48000);
				Heard += 1024;
			}
			// Orange on grey, and white for the length of each beep.
			const bool bLit = std::fmod(At, 1.0) < 0.1;
			const int Bar = static_cast<int>(At * 160) % (Width - 100);
			for (int Y = 0; Y < Height; ++Y)
			{
				uint32_t* Row = reinterpret_cast<uint32_t*>(Pixels.data() + static_cast<size_t>(Y) * Pitch);
				for (int X = 0; X < Width; ++X)
				{
					Row[X] = X >= Bar && X < Bar + 100 ? (200u << 2 | 100u << 12 | 30u << 22) : bLit ? 0x3FFFFFFFu : (128u << 2 | 128u << 12 | 128u << 22);
				}
			}
			const auto Done = std::make_shared<std::atomic<bool>>(false);
			const bool bSmall = At < 2.0; // then the window grows, as with Alt+Enter
			Recorder.picture({Pixels.data(), Pitch, bSmall ? 1281 : Width, bSmall ? 721 : Height, clips::Pixels::Rgb10, static_cast<clips::Time>(At * clips::second)}, Done);
			while (!*Done)
			{
				Sleep(1);
			}
			++Pictures;
			const int Fps = Recorder.getFps();
			if (Fps < 0)
			{
				std::printf("No encoder here\n");
				return 1;
			}
			bSlowed = bSlowed || Fps == 15;
			if (At > 2.0)
			{
				Recorder.setMost(60);
			}
			while (Now() < At + 1.0 / std::max(Fps, 1))
			{
				Sleep(1);
			}
		}
		std::printf("%ls, %d a second asked for, %.1f given\n", Recorder.getName().c_str(), Recorder.getFps(), Pictures / Runs);
		if (!bSlowed || Recorder.getFps() < 30)
		{
			std::printf("It doesn't keep to the most pictures it may take\n");
			return 1;
		}
		std::atomic<bool> bTold{false};
		const double Asking = Now();
		Recorder.save(File, [&](double Seconds) { Said = Seconds; bTold = true; });
		while (!bTold)
		{
			Sleep(1);
		}
		std::printf("saved %.2f s in %.0f ms\n", Said, (Now() - Asking) * 1000);
	}
	return Said >= Keeps && Said < Keeps + 1.6 ? 0 : 1;
}
