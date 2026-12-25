@echo off
rem Starts the game in a window without opening the editor.
rem Anything after the name is passed on, for example:  Ride.bat -course=3   or   Ride.bat -fullscreen
rem Heelside.exe plays the film or shows a picture while the game loads and runs this file again behind it, with HEELSIDE_PICTURE set.
rem Ride.bat -plain does without the picture.
setlocal
if defined HEELSIDE_PICTURE goto game
echo %* | "%SystemRoot%\System32\find.exe" /i "-plain" >nul && goto game

rem The picture's program is made here, by the compiler that comes with Windows, when it is missing or out of date.
set "SHOW=%~dp0Heelside.exe"
set "OLD=1"
if exist "%SHOW%" xcopy /l /d /y "%~dp0Launch\Heelside.cs" "%SHOW%" 2>nul | "%SystemRoot%\System32\find.exe" "Heelside.cs" >nul || set "OLD="
if not exist "%SHOW%" set "OLD=1"
set "NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319"
if defined OLD "%NET%\csc.exe" /nologo "/lib:%NET%\WPF" /r:PresentationCore.dll /r:PresentationFramework.dll /r:WindowsBase.dll /r:WindowsFormsIntegration.dll /r:System.Xaml.dll /target:winexe /optimize "/win32icon:%~dp0Build\Windows\Application.ico" "/out:%SHOW%" "%~dp0Launch\Heelside.cs" >nul 2>nul
if exist "%SHOW%" start "" "%SHOW%" %* && exit /b 0

:game
set "VERSION=5.9"
set "ENGINE="

rem Engines installed by hand are listed per user, ones from the Epic launcher per machine.
for /f "tokens=2,*" %%A in ('reg query "HKCU\SOFTWARE\Epic Games\Unreal Engine\Builds" /v "%VERSION%" 2^>nul ^| "%SystemRoot%\System32\find.exe" "REG_SZ"') do set "ENGINE=%%B"
if not defined ENGINE for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\%VERSION%" /v InstalledDirectory 2^>nul ^| "%SystemRoot%\System32\find.exe" "REG_SZ"') do set "ENGINE=%%B"

if not defined ENGINE (
	echo Unreal Engine %VERSION% is not registered on this PC.
	if not defined HEELSIDE_PICTURE pause
	exit /b 2
)
if not exist "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" (
	echo Unreal Engine %VERSION% is registered at "%ENGINE%", but it is not there.
	if not defined HEELSIDE_PICTURE pause
	exit /b 2
)
if not exist "%~dp0Binaries\Win64\UnrealEditor-SnowboardCarve.dll" (
	echo Building the game first. This takes a minute or two.
	call "%ENGINE%\Engine\Build\BatchFiles\Build.bat" SnowboardCarveEditor Win64 Development "-Project=%~dp0SnowboardCarve.uproject" -WaitMutex
	if errorlevel 1 (
		echo The build failed.
		if not defined HEELSIDE_PICTURE pause
		exit /b 3
	)
)
set "SCREEN=-windowed -resx=1600 -resy=900"
echo %* | "%SystemRoot%\System32\find.exe" /i "-fullscreen" >nul && set "SCREEN="
echo %* | "%SystemRoot%\System32\find.exe" /i "-resx=" >nul && set "SCREEN=-windowed"
rem Behind the picture this waits, so that the picture notices if the game closes early.
set "WAIT="
if defined HEELSIDE_PICTURE set "WAIT=/wait"
start "" %WAIT% "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0SnowboardCarve.uproject" -game %SCREEN% -nosplash %*
