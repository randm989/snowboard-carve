#include "GameUpdate.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformProperties.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/Paths.h"
#include "Together.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	FString Folder()
	{
		return FPaths::Combine(FPlatformProcess::UserTempDir(), TEXT("Heelside"));
	}
	FString Address(const FString& File)
	{
		return FString(UTF8_TO_TCHAR(board::Update::where)) + File;
	}
}

FGameUpdate::FGameUpdate(bool bLook)
{
#if PLATFORM_WINDOWS
	if (!FPlatformProperties::RequiresCookedData())
	{
		return;
	}
	Running = ::CreateMutexW(nullptr, 0, L"HeelsideRunning"); // Release/Heelside.iss looks for this name
	if (bLook)
	{
		IFileManager::Get().DeleteDirectory(*Folder(), false, true); // the installer of this very version
		Look();
	}
#endif
}

FGameUpdate::~FGameUpdate()
{
	*Here = false;
	if (Request)
	{
		Request->CancelRequest();
	}
#if PLATFORM_WINDOWS
	if (Running)
	{
		::CloseHandle(Running);
	}
#endif
}

FString FGameUpdate::GetFile() const
{
	return Folder() / UTF8_TO_TCHAR(News.file.c_str());
}

void FGameUpdate::Look()
{
	Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Address(TEXT("latest.json")));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(20.0f);
	Request->OnProcessRequestComplete().BindLambda([this, Alive = Here](FHttpRequestPtr, FHttpResponsePtr Answer, bool bArrived)
	{
		// Without an answer the game just goes on. It will look again the next time.
		if (*Alive && bArrived && Answer && Answer->GetResponseCode() == 200)
		{
			News.read(TCHAR_TO_UTF8(*Answer->GetContentAsString()), board::Together::version);
		}
	});
	Request->ProcessRequest();
}

void FGameUpdate::Fetch()
{
	News.stage = board::Update::Failed;
	News.got = 0;
	const TSharedPtr<FArchive> File = MakeShareable(IFileManager::Get().CreateFileWriter(*GetFile()));
	if (!File)
	{
		return;
	}
	Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Address(UTF8_TO_TCHAR(News.file.c_str())) + TEXT("?from=update"));
	Request->SetVerb(TEXT("GET"));
	if (!Request->SetResponseBodyReceiveStream(File.ToSharedRef())) // far too big to keep in memory
	{
		return;
	}
	Request->OnRequestProgress64().BindLambda([this, Alive = Here](FHttpRequestPtr, uint64, uint64 Received)
	{
		if (*Alive)
		{
			News.got = static_cast<double>(Received);
		}
	});
	Request->OnProcessRequestComplete().BindLambda([this, File, Alive = Here](FHttpRequestPtr, FHttpResponsePtr Answer, bool bArrived)
	{
		File->Close();
		if (!*Alive)
		{
			return;
		}
		const bool bWhole = bArrived && Answer && Answer->GetResponseCode() == 200 && !File->IsError() && IFileManager::Get().FileSize(*GetFile()) == static_cast<int64>(News.size);
		UE_LOG(LogTemp, Display, TEXT("The new version %s."), bWhole ? TEXT("has arrived") : TEXT("did not arrive whole"));
		News.stage = bWhole ? board::Update::Fetched : board::Update::Failed;
	});
	News.stage = board::Update::Fetching;
	if (!Request->ProcessRequest())
	{
		News.stage = board::Update::Failed;
	}
}

bool FGameUpdate::Proceed()
{
	if (News.stage == board::Update::Offered || News.stage == board::Update::Failed)
	{
		Fetch();
		return false;
	}
	if (News.stage != board::Update::Fetched)
	{
		return false;
	}
	FProcHandle Setup = FPlatformProcess::CreateProc(*GetFile(), TEXT("/SILENT /SUPPRESSMSGBOXES /NORESTART /UPDATE=1"), true, false, false, nullptr, 0, nullptr, nullptr);
	if (!Setup.IsValid())
	{
		News.stage = board::Update::Failed;
		return false;
	}
	FPlatformProcess::CloseProc(Setup);
	return true;
}
