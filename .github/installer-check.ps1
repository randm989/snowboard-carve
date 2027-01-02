# Builds the installer round a pretend game and goes through what happens to a player's folder: install, play, update,
# an older version on top of a newer one, uninstall. Needs Inno Setup.
$ErrorActionPreference = 'Stop'
$bad = 0
function Check($good, $what) { if ($good) { "pass  $what" } else { $script:bad++; "::error::FAIL  $what" } }
$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 7\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 7\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe" | Where-Object { Test-Path $_ } | Select-Object -First 1
$work = "$env:RUNNER_TEMP\installer"
$app = "$env:LOCALAPPDATA\Programs\Heelside"
. "$PSScriptRoot\..\Release\files.ps1"

# A program that only writes down that it was started.
New-Item -ItemType Directory -Force $work | Out-Null
'using System.IO; class P { static void Main() { File.AppendAllText(Path.Combine(System.AppDomain.CurrentDomain.BaseDirectory, "started.txt"), "x"); } }' | Set-Content "$work\p.cs"
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo "/out:$work\p.exe" "$work\p.cs"

# The user name goes out of a program, in both ways that it can be written there, and the program still runs.
'class N { static int Main() { return "C:\\Users\\somebody\\src".Length + "https://somebody.example".Length; } }' | Set-Content "$work\n.cs"
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo "/out:$work\n.exe" "$work\n.cs"
[IO.File]::AppendAllText("$work\n.exe", 'c:\users\Somebody\a.cpp')
$long = (Get-Item "$work\n.exe").Length
$left = Hide-Name "$work\n.exe" 'somebody' @('somebody.example')
$ran = Start-Process "$work\n.exe" -PassThru -Wait
Check ($left -eq 0 -and (Get-Item "$work\n.exe").Length -eq $long -and $ran.ExitCode -eq 45) 'the user name goes out of a program, which still runs'
Check ((Hide-Name "$work\n.exe" 'somebody') -eq 1) 'and is counted where it stays'

function Pretend($version, $files) {
	$game = "$work\$version"
	foreach ($name in $files.Keys) {
		New-Item -ItemType Directory -Force (Split-Path "$game\$name") | Out-Null
		Set-Content -NoNewline -Path "$game\$name" -Value $files[$name]
	}
	Copy-Item "$work\p.exe" "$game\Heelside.exe"
	Write-FileList $game
	& $iscc /Qp "/DVersion=$version" "/DSource=$game" "/DOutput=$work" Release\Heelside.iss
	if ($LASTEXITCODE) { throw "the installer for $version was not built" }
}
function Install($version, $more) {
	$p = Start-Process "$work\Heelside-Setup-$version.exe" (@('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=$work\$version.log") + $more) -PassThru -Wait
	return $p.ExitCode
}
function Said($name) { if (Test-Path "$app\$name") { Get-Content -Raw "$app\$name" } else { '(gone)' } }

$levels = 'SnowboardCarve\Levels'
Pretend 100 @{ 'Engine\old.dll' = 'old'; 'SnowboardCarve\Content\game.pak' = 'one'; 'SnowboardCarve\BoardSim\data\gone\only-in-100.txt' = 'x'; "$levels\same.json" = 's'; "$levels\better.json" = 'b1'; "$levels\changed.json" = 'c1'; "$levels\dropped.json" = 'd'; "$levels\dropped-changed.json" = 'e' }
Pretend 101 @{ 'Engine\new.dll' = 'new'; 'SnowboardCarve\Content\game.pak' = 'two'; "$levels\same.json" = 's'; "$levels\better.json" = 'b2'; "$levels\changed.json" = 'c2'; "$levels\taken.json" = 't' }

Check ((Install 100) -eq 0 -and (Said 'SnowboardCarve\Content\game.pak') -eq 'one') 'installs without an administrator'
Check (-not (Test-Path "$app\started.txt")) 'and a silent install does not start the game'
# The player plays, makes a level and changes three of ours. One of theirs has a name that the next version takes.
New-Item -ItemType Directory -Force "$app\SnowboardCarve\Saved\Rides" | Out-Null
$mine = @{ 'SnowboardCarve\Saved\Ride.txt' = 'my stars'; 'SnowboardCarve\Saved\Rides\1.ride' = 'my ride'; "$levels\my-own.json" = 'my level'; "$levels\my-own.report.md" = 'its report'; "$levels\changed.json" = 'my change'; "$levels\dropped-changed.json" = 'my other change'; "$levels\taken.json" = 'mine too' }
foreach ($name in $mine.Keys) { Set-Content -NoNewline -Path "$app\$name" -Value $mine[$name] }

# While the game runs, nothing may be touched.
$held = New-Object System.Threading.Mutex($false, 'HeelsideRunning')
Check ((Install 101) -ne 0 -and (Said 'SnowboardCarve\Content\game.pak') -eq 'one') 'refuses while the game runs'
# An update that the game started waits until it has closed.
$job = Start-Process "$work\Heelside-Setup-101.exe" '/SILENT', '/SUPPRESSMSGBOXES', '/UPDATE=1', "/LOG=$work\update.log" -PassThru
Start-Sleep 5
Check (-not $job.HasExited -and (Said 'SnowboardCarve\Content\game.pak') -eq 'one') 'an update waits for the game to close'
$held.Dispose()
$job.WaitForExit()
Start-Sleep 2
Check ($job.ExitCode -eq 0 -and (Said 'SnowboardCarve\Content\game.pak') -eq 'two' -and (Said 'Engine\new.dll') -eq 'new') 'and then puts the new version there'
Check ((Said 'started.txt') -eq 'x') 'and starts it, once'
Check (-not (Test-Path "$app\Engine\old.dll") -and -not (Test-Path "$app\SnowboardCarve\BoardSim\data\gone")) 'what only the old version had is gone, with its folder'
foreach ($name in 'SnowboardCarve\Saved\Ride.txt', 'SnowboardCarve\Saved\Rides\1.ride', "$levels\my-own.json", "$levels\my-own.report.md", "$levels\dropped-changed.json") { Check ((Said $name) -eq $mine[$name]) "$name is still the player's" }
Check ((Said "$levels\better.json") -eq 'b2' -and -not (Test-Path "$app\$levels\dropped.json") -and -not (Test-Path "$app\$levels\better-mine.json")) 'levels of ours that nobody changed are brought up to date'
Check ((Said "$levels\changed.json") -eq 'c2' -and (Said "$levels\changed-mine.json") -eq 'my change') 'a changed one is kept beside the new one'
Check ((Said "$levels\taken.json") -eq 't' -and (Said "$levels\taken-mine.json") -eq 'mine too') 'and so is one whose name was taken'

Check ((Install 101) -eq 0 -and -not (Test-Path "$app\$levels\changed-mine-2.json")) 'the same version again changes nothing'
Install 100 | Out-Null
Check ((Said 'SnowboardCarve\Content\game.pak') -eq 'two') 'an older one does not replace a newer one unasked'
$known = Get-ChildItem 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall' | Where-Object { $_.GetValue('DisplayName') -eq 'Heelside' }
Check (@($known).Count -eq 1 -and $known.GetValue('DisplayVersion') -eq '101') 'Windows lists it once'

Start-Process "$app\unins000.exe" '/VERYSILENT' -Wait
Start-Sleep 3
Check (-not (Test-Path "$app\Heelside.exe") -and -not (Test-Path "$app\SnowboardCarve\Content") -and (Said 'SnowboardCarve\Saved\Ride.txt') -eq 'my stars' -and (Said "$levels\my-own.json") -eq 'my level') 'an uninstall leaves only what the player made, and levels'
Check ((Install 101) -eq 0 -and (Said 'SnowboardCarve\Saved\Ride.txt') -eq 'my stars' -and -not (Test-Path "$app\$levels\better-mine.json")) 'and they are there again after the next install'
if ($bad) { "$bad FAILED"; Get-Content "$work\update.log" | Select-Object -Last 60; exit 1 }
'all passed'
