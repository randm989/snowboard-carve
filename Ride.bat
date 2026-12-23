@echo off
rem Starts the game in a window without opening the editor.
rem Anything after the name is passed on, for example:  Ride.bat -course=3   or   Ride.bat -fullscreen
setlocal
set "VERSION=5.9"
set "ENGINE="

rem Engines installed by hand are listed per user, ones from the Epic launcher per machine.
for /f "tokens=2,*" %%A in ('reg query "HKCU\SOFTWARE\Epic Games\Unreal Engine\Builds" /v "%VERSION%" 2^>nul ^| find "REG_SZ"') do set "ENGINE=%%B"
if not defined ENGINE for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\%VERSION%" /v InstalledDirectory 2^>nul ^| find "REG_SZ"') do set "ENGINE=%%B"

if not defined ENGINE (
	echo Unreal Engine %VERSION% is not registered on this PC.
	pause
	exit /b 1
)
if not exist "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" (
	echo Unreal Engine %VERSION% is registered at "%ENGINE%", but it is not there.
	pause
	exit /b 1
)
if not exist "%~dp0Binaries\Win64\UnrealEditor-SnowboardCarve.dll" (
	echo Building the game first. This takes a minute or two.
	call "%ENGINE%\Engine\Build\BatchFiles\Build.bat" SnowboardCarveEditor Win64 Development "-Project=%~dp0SnowboardCarve.uproject" -WaitMutex
	if errorlevel 1 (
		echo The build failed.
		pause
		exit /b 1
	)
)
set "SCREEN=-windowed -resx=1280 -resy=720"
echo %* | find /i "-fullscreen" >nul && set "SCREEN="
echo %* | find /i "-resx=" >nul && set "SCREEN=-windowed"
start "" "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0SnowboardCarve.uproject" -game %SCREEN% -nosplash %*
