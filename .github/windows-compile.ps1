# Compiles the ride and its tests with Microsoft's compiler, without running them. It finds what g++ lets through and
# the Unreal build on Windows does not. Run from a Visual Studio prompt at the repository root.
$bad = 0
$common = '/nologo', '/c', '/bigobj', '/std:c++20', '/permissive-', '/EHsc', '/Zc:__cplusplus', '/D_USE_MATH_DEFINES', '/D_CRT_SECURE_NO_WARNINGS',
	'/IBoardSim/core', '/IBoardSim/tests', "/Fo$env:RUNNER_TEMP\"
# Unreal turns these into errors: names that hide other names, and mixing bool with other numbers under |.
$strict = '/we4456', '/we4457', '/we4458', '/we4459', '/we4805'

function Compile($file, $source, $options) {
	$said = & cl @common @options $source 2>&1
	if ($LASTEXITCODE -eq 0) { return }
	$script:bad++
	$first = "$($said | Select-String 'error' | Select-Object -First 1)".Replace("$PWD\", '')
	Write-Output "::error file=$file::$first"
	$said | Select-String 'error' | Select-Object -First 12 | ForEach-Object { "  $_" }
}

# The game compiles only the headers, so only those have to be this strict.
$all = "$env:RUNNER_TEMP\headers.cpp"
Get-ChildItem BoardSim/core -Recurse -Filter *.h | ForEach-Object { "#include `"$($_.FullName)`"" } | Set-Content $all
Compile 'BoardSim/core' $all $strict

foreach ($test in Get-ChildItem BoardSim/tests/test_*.cpp) {
	if (Select-String -Quiet -Path $test.FullName -Pattern 'sys/wait.h') { continue } # needs Linux
	Compile "BoardSim/tests/$($test.Name)" $test.FullName @()
}
# What a split screen asks of Windows has nothing of Unreal in it.
$pair = "$env:RUNNER_TEMP\pair.cpp"
"#include `"$PWD\Source\SnowboardCarve\PairWindows.h`"" | Set-Content $pair
Compile 'Source/SnowboardCarve/PairWindows.h' $pair $strict
$clip = "$env:RUNNER_TEMP\clip.cpp"
"#include `"$PWD\Source\SnowboardCarve\ClipWindows.h`"" | Set-Content $clip
Compile 'Source/SnowboardCarve/ClipWindows.h' $clip $strict

# The program that plays the film while the game loads, compiled as Ride.bat does it.
$net = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
$said = & "$net\csc.exe" /nologo "/lib:$net\WPF" /r:PresentationCore.dll /r:PresentationFramework.dll /r:WindowsBase.dll /r:WindowsFormsIntegration.dll /r:System.Xaml.dll /target:winexe "/out:$env:RUNNER_TEMP\Heelside.exe" Launch\Heelside.cs 2>&1
if ($LASTEXITCODE -ne 0) {
	$bad++
	Write-Output "::error file=Launch/Heelside.cs::$($said | Select-String 'error' | Select-Object -First 1)"
}

# And the one that listens, as Talk.bat does it.
$said = & "$net\csc.exe" /nologo "/lib:$net\WPF" /r:System.Speech.dll /r:System.Drawing.dll /r:System.Web.Extensions.dll "/out:$env:RUNNER_TEMP\Talk.exe" Launch\Talk.cs 2>&1
if ($LASTEXITCODE -ne 0) {
	$bad++
	Write-Output "::error file=Launch/Talk.cs::$($said | Select-String 'error' | Select-Object -First 1)"
}

Write-Output "$bad did not compile"
exit [int]($bad -gt 0)
