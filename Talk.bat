@echo off
rem Starts the game so that a level can be changed by talking about it: pause, hold T (or Triangle), say what to change.
rem For development. Anything after the name goes to the game, for example:  Talk.bat -level=sawmill
setlocal
cd /d "%~dp0"

if defined TALK_ONLY_SETUP goto speech
where claude >nul 2>nul || (
	echo Claude Code is not installed on this PC, or not on the PATH. See https://code.claude.com/docs
	pause
	exit /b 2
)
claude auth status >nul 2>nul || (
	echo Claude Code has to be signed in once. A browser window opens for that.
	call claude auth login
	claude auth status >nul 2>nul || (
		echo It is still not signed in.
		pause
		exit /b 3
	)
)

:speech
rem What turns speech into words, on this PC: whisper.cpp (MIT) and its small English model, about 490 MB, once.
set "WHISPER=%~dp0Saved\Live\whisper"
if not exist "%WHISPER%" mkdir "%WHISPER%"
if not exist "%WHISPER%\whisper-cli.exe" (
	echo Getting whisper.cpp...
	curl.exe -fL --retry 3 -o "%WHISPER%\whisper.zip" https://github.com/ggml-org/whisper.cpp/releases/download/v1.9.0/whisper-bin-x64.zip || goto nospeech
	call :check "%WHISPER%\whisper.zip" 00c4304b6be363a224a4b69829df49009f74131df8c3ce6a5878b89a11cd26ef || goto nospeech
	"%SystemRoot%\System32\tar.exe" -xf "%WHISPER%\whisper.zip" -C "%WHISPER%" --strip-components=1 || goto nospeech
	del "%WHISPER%\whisper.zip"
)
if not exist "%WHISPER%\ggml-small.en.bin" (
	echo Getting its model, about 490 MB...
	curl.exe -fL --retry 3 -o "%WHISPER%\model.part" https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en.bin || goto nospeech
	call :check "%WHISPER%\model.part" c6138d6d58ecc8322097e0f987c32f1be8bb0a18532a3f88f734d1bbf9c41e5d || goto nospeech
	ren "%WHISPER%\model.part" ggml-small.en.bin
)

set "NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319"
"%NET%\csc.exe" /nologo "/lib:%NET%\WPF" /r:System.Speech.dll /r:System.Drawing.dll /r:System.Web.Extensions.dll /optimize "/out:%~dp0Talk.exe" "%~dp0Launch\Talk.cs"
if not exist "%~dp0Talk.exe" (
	echo Talk.exe could not be made.
	pause
	exit /b 4
)
if defined TALK_ONLY_SETUP exit /b 0
start "Heelside listens" /min "%~dp0Talk.exe"
call "%~dp0Ride.bat" -live %*
exit /b

:check
for /f "skip=1 delims=" %%H in ('certutil -hashfile "%~1" SHA256') do (
	if /i "%%H"=="%~2" exit /b 0
	echo %~1 is not what it should be.
	del "%~1"
	exit /b 1
)
exit /b 1

:nospeech
echo What turns speech into words could not be fetched.
pause
exit /b 5
