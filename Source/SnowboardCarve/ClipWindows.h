// Keeps the last seconds of picture and sound, encoded, and writes them to an .mp4 on request. Windows does the work
// (Media Foundation), on the graphics chip's own video encoder if it has one, so the game itself hardly notices.
// Nothing of Unreal is in here, so that .github/clip-check.cpp can try it on any Windows computer.
#pragma once
#include "Clips.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <codecapi.h>
#include <icodecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <shlobj.h>
#include <wrl/client.h>
#undef near // windows.h makes these words vanish from every file compiled after this one
#undef far
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace clipwindows
{
	using Microsoft::WRL::ComPtr;

	/** The player's Videos folder, wherever Windows has it. Empty if it has none. */
	inline std::wstring videosFolder()
	{
		PWSTR Path = nullptr;
		std::wstring Found;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos, 0, nullptr, &Path)))
		{
			Found = Path;
		}
		CoTaskMemFree(Path);
		return Found;
	}

	/** Media Foundation for one thread, for as long as this lives. Some Windows editions come without it. */
	class Media
	{
	public:
		Media()
		{
			bCom = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			bOn = isThere() && SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
		}
		~Media()
		{
			if (bOn)
			{
				MFShutdown();
			}
			if (bCom)
			{
				CoUninitialize();
			}
		}
		Media(const Media&) = delete;
		Media& operator=(const Media&) = delete;
		bool isOn() const { return bOn; }

	private:
		static bool isThere() { return LoadLibraryW(L"mfplat.dll") && LoadLibraryW(L"mfreadwrite.dll"); }
		bool bCom = false, bOn = false;
	};

	/** H.264 out of NV12 pictures. */
	class Encoder
	{
	public:
		~Encoder() { close(); }

		/** Most is how many pictures a second it may be, if it could do more. */
		bool open(clips::Size InSize, bool bAllowHardware, int InMost)
		{
			close();
			Size = InSize;
			Most = InMost;
			return (bAllowHardware && find(true)) || find(false);
		}
		bool isHardware() const { return Events != nullptr; }
		const std::wstring& getName() const { return Name; }

		/** Gives it a picture and collects whatever it has finished. False if it no longer works. */
		bool encode(clips::Painter& Painter, const clips::Shot& Shot, clips::Time Length, std::vector<clips::Packet>& Out)
		{
			if (Events)
			{
				for (int Tries = 0; Wanted == 0; ++Tries) // it says when it can take one more
				{
					if (!collect(Out))
					{
						return false;
					}
					if (Wanted == 0 && Tries > 60)
					{
						return true; // busy, so this one is left out
					}
					if (Wanted == 0)
					{
						Sleep(1);
					}
				}
			}
			const DWORD Bytes = static_cast<DWORD>(Size.width) * static_cast<DWORD>(Size.height) * 3 / 2;
			ComPtr<IMFMediaBuffer> Buffer;
			ComPtr<IMFSample> Sample;
			BYTE* Data = nullptr;
			if (FAILED(MFCreateAlignedMemoryBuffer(Bytes, MF_64_BYTE_ALIGNMENT, &Buffer)) || FAILED(MFCreateSample(&Sample)) || FAILED(Buffer->Lock(&Data, nullptr, nullptr)))
			{
				return false;
			}
			Painter.paint(Shot, Size, Data, Size.width);
			Buffer->Unlock();
			Buffer->SetCurrentLength(Bytes);
			Sample->AddBuffer(Buffer.Get());
			Sample->SetSampleTime(Shot.time);
			Sample->SetSampleDuration(Length);
			if (FAILED(Transform->ProcessInput(0, Sample.Get(), 0)))
			{
				return false;
			}
			++Inside;
			Wanted -= Events ? 1 : 0;
			return collect(Out);
		}

		/** Whatever is finished by now. */
		bool collect(std::vector<clips::Packet>& Out)
		{
			if (!Events)
			{
				while (true)
				{
					const HRESULT Got = take(Out);
					if (Got == MF_E_TRANSFORM_NEED_MORE_INPUT)
					{
						return true;
					}
					if (FAILED(Got))
					{
						return false;
					}
				}
			}
			ComPtr<IMFMediaEvent> Event;
			while (true)
			{
				const HRESULT Got = Events->GetEvent(MF_EVENT_FLAG_NO_WAIT, Event.ReleaseAndGetAddressOf());
				if (Got == MF_E_NO_EVENTS_AVAILABLE)
				{
					return true;
				}
				MediaEventType Kind = MEUnknown;
				HRESULT Status = S_OK;
				if (FAILED(Got) || FAILED(Event->GetType(&Kind)) || FAILED(Event->GetStatus(&Status)) || FAILED(Status))
				{
					return false;
				}
				if (Kind == METransformNeedInput)
				{
					++Wanted;
				}
				else if (Kind == METransformHaveOutput && FAILED(take(Out)))
				{
					return false;
				}
			}
		}
		/** Pictures that went in and have yet to come out. */
		int getInside() const { return Inside; }

		void close()
		{
			if (Transform)
			{
				Transform->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
				ComPtr<IMFShutdown> Shutdown;
				if (SUCCEEDED(Transform.As(&Shutdown)))
				{
					Shutdown->Shutdown();
				}
			}
			Events.Reset();
			Transform.Reset();
			Wanted = Inside = 0;
		}

		/** What the video says of itself, for the file. */
		static ComPtr<IMFMediaType> describe(clips::Size Of, int Fps, const std::vector<uint8_t>& Header)
		{
			ComPtr<IMFMediaType> Type;
			if (FAILED(MFCreateMediaType(&Type)))
			{
				return nullptr;
			}
			Type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
			Type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
			Type->SetUINT32(MF_MT_AVG_BITRATE, bitrate(Of, Fps));
			Type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
			Type->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
			MFSetAttributeSize(Type.Get(), MF_MT_FRAME_SIZE, static_cast<UINT32>(Of.width), static_cast<UINT32>(Of.height));
			MFSetAttributeRatio(Type.Get(), MF_MT_FRAME_RATE, static_cast<UINT32>(Fps), 1);
			MFSetAttributeRatio(Type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
			color(Type.Get());
			if (!Header.empty())
			{
				Type->SetBlob(MF_MT_MPEG_SEQUENCE_HEADER, Header.data(), static_cast<UINT32>(Header.size()));
			}
			return Type;
		}
		/** Pictures a second. Without a chip for it the processor does the work, so it gets half as many. */
		int getFps() const { return getFps(Most); }
		int getFps(int IfMost) const { return std::min(IfMost, Events ? 60 : 30); }

	private:
		static UINT32 bitrate(clips::Size Of, int Fps) { return static_cast<UINT32>(Of.width * double(Of.height) * Fps * (Fps > 30 ? 0.14 : 0.2)); } // 12 million a second for 1600 x 900
		static void color(IMFMediaType* Type)
		{
			Type->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
			Type->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
			Type->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
			Type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
		}

		bool find(bool bHardware)
		{
			const MFT_REGISTER_TYPE_INFO From{MFMediaType_Video, MFVideoFormat_NV12}, To{MFMediaType_Video, MFVideoFormat_H264};
			IMFActivate** All = nullptr;
			UINT32 Count = 0;
			if (FAILED(MFTEnumEx(MFT_CATEGORY_VIDEO_ENCODER, (bHardware ? MFT_ENUM_FLAG_HARDWARE : MFT_ENUM_FLAG_SYNCMFT) | MFT_ENUM_FLAG_SORTANDFILTER, &From, &To, &All, &Count)))
			{
				return false;
			}
			bool bFound = false;
			for (UINT32 Index = 0; Index < Count; ++Index)
			{
				if (!bFound && SUCCEEDED(All[Index]->ActivateObject(IID_PPV_ARGS(Transform.ReleaseAndGetAddressOf()))))
				{
					bFound = begin(bHardware);
					if (bFound)
					{
						WCHAR* Said = nullptr;
						UINT32 Length = 0;
						Name = SUCCEEDED(All[Index]->GetAllocatedString(MFT_FRIENDLY_NAME_Attribute, &Said, &Length)) ? Said : L"an encoder";
						CoTaskMemFree(Said);
					}
					else
					{
						close();
						All[Index]->ShutdownObject();
					}
				}
				All[Index]->Release();
			}
			CoTaskMemFree(All);
			return bFound;
		}

		bool begin(bool bHardware)
		{
			ComPtr<IMFAttributes> Attributes;
			UINT32 bAsync = 0;
			if (SUCCEEDED(Transform->GetAttributes(&Attributes)) && Attributes)
			{
				Attributes->GetUINT32(MF_TRANSFORM_ASYNC, &bAsync);
				if (bAsync)
				{
					Attributes->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, 1);
				}
				Attributes->SetUINT32(MF_LOW_LATENCY, 1);
			}
			if (bHardware && (!bAsync || FAILED(Transform.As(&Events))))
			{
				return false;
			}
			const int Fps = getFps();
			ComPtr<ICodecAPI> Codec;
			if (SUCCEEDED(Transform.As(&Codec))) // wishes, and each encoder knows only some of them
			{
				VARIANT Value{};
				const auto Wish = [&](const GUID& What, ULONG Number) { Value.vt = VT_UI4; Value.ulVal = Number; Codec->SetValue(&What, &Value); };
				Wish(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_CBR);
				Wish(CODECAPI_AVEncCommonMeanBitRate, bitrate(Size, Fps));
				Wish(CODECAPI_AVEncMPVGOPSize, static_cast<ULONG>(Fps)); // a clip can begin once a second
				Wish(CODECAPI_AVEncMPVDefaultBPictureCount, 0);			 // so pictures come out in the order they went in
				Value.vt = VT_BOOL;
				Value.boolVal = VARIANT_TRUE;
				Codec->SetValue(&CODECAPI_AVLowLatencyMode, &Value);
			}
			const ComPtr<IMFMediaType> To = describe(Size, Fps, {});
			ComPtr<IMFMediaType> From;
			if (!To || FAILED(Transform->SetOutputType(0, To.Get(), 0)) || FAILED(MFCreateMediaType(&From)))
			{
				return false;
			}
			From->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
			From->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
			From->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
			From->SetUINT32(MF_MT_DEFAULT_STRIDE, static_cast<UINT32>(Size.width));
			MFSetAttributeSize(From.Get(), MF_MT_FRAME_SIZE, static_cast<UINT32>(Size.width), static_cast<UINT32>(Size.height));
			MFSetAttributeRatio(From.Get(), MF_MT_FRAME_RATE, static_cast<UINT32>(Fps), 1);
			MFSetAttributeRatio(From.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
			color(From.Get());
			return SUCCEEDED(Transform->SetInputType(0, From.Get(), 0)) && SUCCEEDED(Transform->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0))
				&& SUCCEEDED(Transform->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0));
		}

		HRESULT take(std::vector<clips::Packet>& Out)
		{
			MFT_OUTPUT_STREAM_INFO Info{};
			HRESULT Got = Transform->GetOutputStreamInfo(0, &Info);
			if (FAILED(Got))
			{
				return Got;
			}
			ComPtr<IMFSample> Ours;
			if (!(Info.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES)))
			{
				ComPtr<IMFMediaBuffer> Room;
				const DWORD Bytes = std::max<DWORD>(Info.cbSize, static_cast<DWORD>(Size.width * Size.height * 2));
				if (FAILED(Got = MFCreateSample(&Ours)) || FAILED(Got = MFCreateMemoryBuffer(Bytes, &Room)))
				{
					return Got;
				}
				Ours->AddBuffer(Room.Get());
			}
			MFT_OUTPUT_DATA_BUFFER Data{};
			Data.pSample = Ours.Get();
			DWORD Status = 0;
			Got = Transform->ProcessOutput(0, 1, &Data, &Status);
			ComPtr<IMFSample> Sample;
			if (Data.pSample == Ours.Get())
			{
				Sample = Ours;
			}
			else
			{
				Sample.Attach(Data.pSample);
			}
			if (Data.pEvents)
			{
				Data.pEvents->Release();
			}
			if (Got == MF_E_TRANSFORM_STREAM_CHANGE) // it wants its own idea of the format confirmed
			{
				ComPtr<IMFMediaType> Type;
				return SUCCEEDED(Got = Transform->GetOutputAvailableType(0, 0, &Type)) ? Transform->SetOutputType(0, Type.Get(), 0) : Got;
			}
			if (FAILED(Got) || !Sample)
			{
				return FAILED(Got) ? Got : S_OK;
			}
			ComPtr<IMFMediaBuffer> Buffer;
			BYTE* Bytes = nullptr;
			DWORD Length = 0;
			if (FAILED(Got = Sample->ConvertToContiguousBuffer(&Buffer)) || FAILED(Got = Buffer->Lock(&Bytes, nullptr, &Length)))
			{
				return Got;
			}
			clips::Packet Packet;
			Packet.bytes.assign(Bytes, Bytes + Length);
			Buffer->Unlock();
			LONGLONG Time = 0;
			Sample->GetSampleTime(&Time);
			Packet.time = Time;
			UINT32 bWhole = 0;
			Sample->GetUINT32(MFSampleExtension_CleanPoint, &bWhole);
			Packet.whole = bWhole != 0;
			--Inside;
			if (Length > 0)
			{
				Out.push_back(std::move(Packet));
			}
			return S_OK;
		}

		ComPtr<IMFTransform> Transform;
		ComPtr<IMFMediaEventGenerator> Events; // only a hardware one has these
		clips::Size Size;
		std::wstring Name;
		int Wanted = 0, Inside = 0, Most = 60;
	};

	/** Everything that goes into one file. */
	struct Cut
	{
		std::vector<clips::Kept> Pictures;
		std::vector<int16_t> Sound; // two channels, from the first picture on
		std::vector<uint8_t> Header;
		clips::Size Size;
		int Fps = 60, Rate = 48000;
	};

	/** Writes an .mp4. The pictures go in as they are, and the sound becomes AAC. */
	inline bool write(const Cut& From, const std::wstring& File)
	{
		const Media On;
		if (!On.isOn() || From.Pictures.size() < 2 || From.Header.empty())
		{
			return false;
		}
		const std::wstring Part = File + L".part"; // so that nobody opens half a video
		const auto Write = [&]() -> HRESULT
		{
			ComPtr<IMFAttributes> How;
			ComPtr<IMFSinkWriter> Writer;
			HRESULT Went = MFCreateAttributes(&How, 2);
			if (FAILED(Went))
			{
				return Went;
			}
			How->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
			How->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, 1);
			if (FAILED(Went = MFCreateSinkWriterFromURL(Part.c_str(), nullptr, How.Get(), &Writer)))
			{
				return Went;
			}
			DWORD Video = 0, Audio = 0;
			const ComPtr<IMFMediaType> Same = Encoder::describe(From.Size, From.Fps, From.Header);
			if (!Same || FAILED(Went = Writer->AddStream(Same.Get(), &Video)) || FAILED(Went = Writer->SetInputMediaType(Video, Same.Get(), nullptr)))
			{
				return Same ? Went : E_FAIL;
			}
			const bool bSound = !From.Sound.empty();
			if (bSound)
			{
				const auto Describe = [&](const GUID& Kind, UINT32 Bytes) -> ComPtr<IMFMediaType>
				{
					ComPtr<IMFMediaType> Type;
					if (SUCCEEDED(MFCreateMediaType(&Type)))
					{
						Type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
						Type->SetGUID(MF_MT_SUBTYPE, Kind);
						Type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
						Type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
						Type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32>(From.Rate));
						Type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, Bytes);
					}
					return Type;
				};
				const ComPtr<IMFMediaType> Aac = Describe(MFAudioFormat_AAC, 24000), Pcm = Describe(MFAudioFormat_PCM, static_cast<UINT32>(From.Rate) * 4);
				if (!Aac || !Pcm)
				{
					return E_FAIL;
				}
				Pcm->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
				if (FAILED(Went = Writer->AddStream(Aac.Get(), &Audio)) || FAILED(Went = Writer->SetInputMediaType(Audio, Pcm.Get(), nullptr)))
				{
					return Went;
				}
			}
			if (FAILED(Went = Writer->BeginWriting()))
			{
				return Went;
			}
			const auto Send = [&](DWORD Stream, const void* Bytes, size_t Count, clips::Time At, clips::Time Length, bool bWhole) -> HRESULT
			{
				ComPtr<IMFMediaBuffer> Buffer;
				ComPtr<IMFSample> Sample;
				BYTE* To = nullptr;
				HRESULT Sent = MFCreateMemoryBuffer(static_cast<DWORD>(Count), &Buffer);
				if (FAILED(Sent) || FAILED(Sent = MFCreateSample(&Sample)) || FAILED(Sent = Buffer->Lock(&To, nullptr, nullptr)))
				{
					return Sent;
				}
				std::copy_n(static_cast<const BYTE*>(Bytes), Count, To);
				Buffer->Unlock();
				Buffer->SetCurrentLength(static_cast<DWORD>(Count));
				Sample->AddBuffer(Buffer.Get());
				Sample->SetSampleTime(At);
				Sample->SetSampleDuration(Length);
				if (bWhole)
				{
					Sample->SetUINT32(MFSampleExtension_CleanPoint, 1);
				}
				return Writer->WriteSample(Stream, Sample.Get());
			};
			// Side by side, a tenth of a second of sound at a time, so that a player need not jump about in the file.
			const clips::Time Begin = From.Pictures.front()->time;
			const size_t Frames = From.Sound.size() / 2, Step = static_cast<size_t>(From.Rate) / 10;
			size_t Heard = 0;
			for (size_t Index = 0; Index < From.Pictures.size(); ++Index)
			{
				const clips::Packet& Picture = *From.Pictures[Index];
				const clips::Time At = Picture.time - Begin, Length = Index + 1 < From.Pictures.size() ? From.Pictures[Index + 1]->time - Picture.time : clips::second / From.Fps;
				if (FAILED(Went = Send(Video, Picture.bytes.data(), Picture.bytes.size(), At, Length, Picture.whole)))
				{
					return Went;
				}
				while (Heard < Frames && (Index + 1 == From.Pictures.size() || static_cast<clips::Time>(Heard) * clips::second / From.Rate <= At))
				{
					const size_t Count = std::min(Step, Frames - Heard);
					if (FAILED(Went = Send(Audio, From.Sound.data() + Heard * 2, Count * 4, static_cast<clips::Time>(Heard) * clips::second / From.Rate, static_cast<clips::Time>(Count) * clips::second / From.Rate, true)))
					{
						return Went;
					}
					Heard += Count;
				}
			}
			return Writer->Finalize();
		};
		const HRESULT Went = Write();
		if (FAILED(Went) || !MoveFileExW(Part.c_str(), File.c_str(), MOVEFILE_REPLACE_EXISTING))
		{
			DeleteFileW(Part.c_str());
			return false;
		}
		return true;
	}

	/** Runs the encoder on a thread of its own. Everything here may be called from any thread. */
	class Recorder
	{
	public:
		explicit Recorder(bool bInHardware = true) : bHardware(bInHardware), Worker([this] { run(); }) {}
		~Recorder()
		{
			{
				const std::lock_guard<std::mutex> Lock(Door);
				bStop = true;
			}
			Bell.notify_one();
			Worker.join(); // which finishes writing a clip first
		}
		Recorder(const Recorder&) = delete;
		Recorder& operator=(const Recorder&) = delete;

		/** The picture's memory has to stay as it is until *Done. One that comes too soon after the others is left out. */
		void picture(const clips::Shot& Shot, std::shared_ptr<std::atomic<bool>> Done)
		{
			{
				const std::lock_guard<std::mutex> Lock(Door);
				if (Waiting >= 3)
				{
					*Done = true;
					return;
				}
				++Waiting;
				Job New;
				New.Shot = Shot;
				New.Done = std::move(Done);
				Jobs.push_back(std::move(New));
			}
			Bell.notify_one();
		}
		void sound(clips::Time At, std::vector<int16_t> Samples, int Rate)
		{
			Job New;
			New.Shot.time = At;
			New.Samples = std::move(Samples);
			New.Rate = Rate;
			give(std::move(New));
		}
		/** Forgets everything so far, as after a new hill. */
		void clear()
		{
			Job New;
			New.bClear = true;
			give(std::move(New));
		}
		/** Writes what is kept. Told is called on another thread, with how many seconds the clip has, 0 if there was nothing to save or -1 if that failed. */
		void save(std::wstring File, std::function<void(double)> Told)
		{
			Job New;
			New.File = std::move(File);
			New.Told = std::move(Told);
			give(std::move(New));
		}
		/** How much is kept. */
		void setKeep(clips::Time Long) { Keep = Long; }
		/** The most pictures a second it may ask for. A change begins afresh with the next picture. */
		void setMost(int Pictures) { Most = Pictures; }
		/** How many pictures a second it would like. 0 before the first one, and -1 if this computer can't do it. */
		int getFps() const { return Fps; }
		/** What does the work, once there have been pictures. */
		std::wstring getName()
		{
			const std::lock_guard<std::mutex> Lock(Door);
			return Name;
		}

	private:
		struct Job
		{
			clips::Shot Shot; // or only its time, for sound
			std::shared_ptr<std::atomic<bool>> Done;
			std::vector<int16_t> Samples;
			int Rate = 0;
			bool bClear = false;
			std::wstring File;
			std::function<void(double)> Told;
		};
		void give(Job New)
		{
			{
				const std::lock_guard<std::mutex> Lock(Door);
				Jobs.push_back(std::move(New));
			}
			Bell.notify_one();
		}

		void run()
		{
			SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); // the ride comes first
			const Media On;
			if (!On.isOn())
			{
				Fps = -1;
			}
			while (true)
			{
				Job Next;
				{
					std::unique_lock<std::mutex> Lock(Door);
					const auto Ready = [this] { return bStop || !Jobs.empty(); };
					if (Coder.getInside() > 0)
					{
						Bell.wait_for(Lock, std::chrono::milliseconds(4), Ready);
					}
					else
					{
						Bell.wait(Lock, Ready);
					}
					if (Jobs.empty())
					{
						if (bStop)
						{
							break;
						}
					}
					else
					{
						Next = std::move(Jobs.front());
						Jobs.pop_front();
						Waiting -= Next.Done ? 1 : 0;
					}
				}
				if (Next.Done)
				{
					if (Fps >= 0)
					{
						take(Next.Shot);
					}
					*Next.Done = true;
				}
				else if (Next.Rate > 0)
				{
					if (Next.Rate != Heard.rate())
					{
						Heard = clips::Sound(Next.Rate);
					}
					Heard.add(Next.Shot.time, std::move(Next.Samples), Keep + 2 * clips::second);
				}
				else if (Next.bClear)
				{
					gather();
					Seen.clear();
					Heard.clear();
				}
				else if (Next.Told)
				{
					cut(std::move(Next.File), std::move(Next.Told));
				}
				else
				{
					gather();
				}
			}
			if (Writing.joinable())
			{
				Writing.join();
			}
			Coder.close(); // before Media goes
		}

		void take(const clips::Shot& Shot)
		{
			const clips::Size Wanted = clips::sizeFor(Shot.width, Shot.height);
			if (Wanted.width < 128 || Wanted.height < 128)
			{
				return; // a window as good as closed
			}
			const int Limit = Most;
			if (Wanted.width != Size.width || Wanted.height != Size.height || Coder.getFps(Limit) != Coder.getFps())
			{
				Size = Wanted;
				Seen.clear();
				Header.clear();
				if (!Coder.open(Size, bHardware, Limit))
				{
					Fps = -1;
					return;
				}
				Fps = Coder.getFps();
				const std::lock_guard<std::mutex> Lock(Door);
				Name = Coder.getName();
			}
			std::vector<clips::Packet> Out;
			const bool bGood = Coder.encode(Painter, Shot, clips::second / Coder.getFps(), Out);
			store(Out);
			if (!bGood)
			{
				mend();
			}
		}
		void gather()
		{
			std::vector<clips::Packet> Out;
			const bool bGood = Coder.getInside() <= 0 || Coder.collect(Out);
			store(Out);
			if (!bGood)
			{
				mend();
			}
		}
		void store(std::vector<clips::Packet>& Out)
		{
			for (clips::Packet& Packet : Out)
			{
				if (Header.empty() && Packet.whole)
				{
					Header = clips::header(Packet.bytes);
				}
				Seen.add(std::move(Packet), Keep);
			}
		}
		/** It broke down, as after the graphics driver starts anew. The next picture opens it again, or the plain one after a few times. */
		void mend()
		{
			Coder.close();
			Size = clips::Size();
			if (++Broken > 3)
			{
				bHardware = false;
			}
			if (Broken > 6)
			{
				Fps = -1;
			}
		}

		void cut(std::wstring File, std::function<void(double)> Told)
		{
			for (int Tries = 0; Tries < 100 && Coder.getInside() > 0; ++Tries) // what is on its way is the end of the clip
			{
				const int Before = Coder.getInside();
				gather();
				if (Coder.getInside() == Before)
				{
					if (!Coder.isHardware())
					{
						break; // the plain one only goes on with the next picture
					}
					Sleep(1);
				}
			}
			Cut From;
			if (Seen.length() < clips::second)
			{
				Told(Fps < 0 ? -1.0 : 0.0);
				return;
			}
			From.Pictures = Seen.last(Keep);
			const clips::Time Begin = From.Pictures.front()->time, End = From.Pictures.back()->time + clips::second / Coder.getFps();
			if (Heard.rate() == 48000 || Heard.rate() == 44100) // all that Windows' AAC takes
			{
				From.Sound = Heard.between(Begin, End);
			}
			From.Header = Header;
			From.Size = Size;
			From.Fps = Coder.getFps();
			From.Rate = Heard.rate();
			if (Writing.joinable())
			{
				Writing.join(); // the clip before this one
			}
			Writing = std::thread([From = std::move(From), File = std::move(File), Told = std::move(Told), Seconds = double(End - Begin) / double(clips::second)]
			{
				Told(write(From, File) ? Seconds : -1.0);
			});
		}

		std::mutex Door;
		std::condition_variable Bell;
		std::deque<Job> Jobs;
		int Waiting = 0; // pictures among them
		bool bStop = false;
		std::wstring Name;
		std::atomic<int> Fps{0}, Most{60};
		std::atomic<clips::Time> Keep{30 * clips::second};

		// Only the worker touches these.
		Encoder Coder;
		clips::Painter Painter;
		clips::Pictures Seen;
		clips::Sound Heard;
		std::vector<uint8_t> Header;
		clips::Size Size;
		bool bHardware = true;
		int Broken = 0;
		std::thread Writing;

		std::thread Worker; // last, because it starts at once
	};
}
#endif
