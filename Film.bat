@echo off
rem Films a kept ride without a window. For example:  Film.bat Film\example.film   or, for a quick look,  Film.bat Film\example.film --look
rem What a script can say is in Film\README.md.
setlocal
set "ENGINE="
for /f "tokens=2,*" %%A in ('reg query "HKCU\SOFTWARE\Epic Games\Unreal Engine\Builds" /v "5.9" 2^>nul ^| find "REG_SZ"') do set "ENGINE=%%B"
if not defined ENGINE for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul ^| find "REG_SZ"') do set "ENGINE=%%B"
if not defined ENGINE (
	echo Unreal Engine 5.9 is not registered on this PC.
	exit /b 2
)
rem Where Unreal keeps its Python differs between copies of 5.9.
set "PYTHON="
for /f "delims=" %%P in ('dir /s /b "%ENGINE%\Engine\Binaries\ThirdParty\Python3\python.exe" 2^>nul ^| find "Win64\python.exe"') do set "PYTHON=%%P"
if not defined PYTHON (
	echo Unreal's Python was not found.
	exit /b 2
)
"%PYTHON%" "%~dp0Film\film.py" "%ENGINE%" %*
exit /b %ERRORLEVEL%
