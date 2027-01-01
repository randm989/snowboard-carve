@echo off
rem The same as Ride.bat, but over the whole screen, for a TV. Press Windows+P first and pick "Second screen only".
rem On a 4K TV, set Windows to 1920 x 1080 for it, or a laptop has four times as much to draw.
call "%~dp0Ride.bat" -fullscreen %*
