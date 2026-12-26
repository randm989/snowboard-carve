@echo off
rem Finds out what a frame's time goes to, on each of the levels given by number, one after another. About five minutes each.
rem   Measure.bat 19 18 11        Sidewinder, The Long Way Down, Top to Bottom
rem MEASURE_MORE can hold more for the command line, such as -measurequick (about a minute a level).
rem The tables go to Saved\Measure. MEASURE.md says how to read them. Leave the computer alone meanwhile, and plugged in.
setlocal
if "%~1"=="" echo Give the numbers of the levels, for example: Measure.bat 19 18 11 & exit /b 1
rem With this set Ride.bat shows no picture and waits until the game has closed.
set "HEELSIDE_PICTURE=1"
:next
if "%~1"=="" exit /b 0
call "%~dp0Ride.bat" -measure -course=%~1 -lightlevel=1 %MEASURE_MORE%
rem /1 keeps the name of this file, which holds the folder.
shift /1
goto next
