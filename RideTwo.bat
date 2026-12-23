@echo off
rem Two copies of the game on this computer, riding together without Steam: one hosts and the other joins.
rem Click a window to steer in it. The second keeps its settings and tracks in a folder of its own.
call "%~dp0Ride.bat" -nearby -friends=host -name=One -course=1 -winx=0 -winy=40 -resx=940 -resy=530 %*
timeout /t 15 /nobreak >nul
call "%~dp0Ride.bat" -nearby -friends=join -name=Two -ride -saveddirsuffix=Two -winx=960 -winy=40 -resx=940 -resy=530 %*
