# Makes a clip with the same code as the game's and looks at the file with Windows' own eyes. Run from a Visual Studio
# prompt at the repository root. GitHub's machines have no video encoder in their graphics, so it is the plain one that is tried.
param([string]$out = "$env:RUNNER_TEMP\clip.mp4")
if (Get-Command Install-WindowsFeature -ErrorAction SilentlyContinue) { Install-WindowsFeature Server-Media-Foundation | Out-Null }
& cl /nologo /std:c++20 /O2 /permissive- /EHsc /D_USE_MATH_DEFINES /D_CRT_SECURE_NO_WARNINGS /W3 /IBoardSim/core .github\clip-check.cpp "/Fe$env:RUNNER_TEMP\clip-check.exe" "/Fo$env:RUNNER_TEMP\clip-check.obj" `
	mfplat.lib mfreadwrite.lib mfuuid.lib ole32.lib shell32.lib user32.lib
if ($LASTEXITCODE -ne 0) { Write-Output '::error file=Source/SnowboardCarve/ClipWindows.h::The clip check does not compile'; exit 1 }
& "$env:RUNNER_TEMP\clip-check.exe" $out
if ($LASTEXITCODE -ne 0) { Write-Output '::error file=Source/SnowboardCarve/ClipWindows.h::No clip was made'; exit 1 }
$file = Get-Item $out
$folder = (New-Object -ComObject Shell.Application).Namespace($file.DirectoryName)
Write-Output "$([math]::Round($file.Length / 1MB, 1)) MB, length $($folder.GetDetailsOf($folder.ParseName($file.Name), 27))"
exit 0
