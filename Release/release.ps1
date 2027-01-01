<#
Makes the version that friends download, out of the one in this folder, and puts it online. See README.md here.

	Release\release.ps1 -NoUpload                 only makes the installer, in Saved\Release
	doppler run -- powershell -File Release\release.ps1
	doppler run -- powershell -File Release\release.ps1 -Setup      once: the storage, the address and the counter

Needs Unreal, Inno Setup (winget install JRSoftware.InnoSetup) and for -Setup Node. CLOUDFLARE_API_TOKEN and
CLOUDFLARE_ACCOUNT_ID come from Doppler. Neither is ever printed or written down.
#>
param([switch]$Setup, [switch]$NoUpload, [string]$Packaged)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$out = "$root\Saved\Release"
$bucket = 'heelside-downloads'
$site = 'https://download.joshrutz.com'
. "$PSScriptRoot\files.ps1"
function Step($words) { "`n== $words"; $script:began = Get-Date }
function Run($what, $with) { & $what @with; if ($LASTEXITCODE) { throw "$what ended with $LASTEXITCODE" } }
function Hash($text) { -join ([Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes($text)) | ForEach-Object { $_.ToString('x2') }) }
New-Item -ItemType Directory -Force $out | Out-Null

$token = $env:CLOUDFLARE_API_TOKEN; $account = $env:CLOUDFLARE_ACCOUNT_ID
if (-not $NoUpload -and (-not $token -or -not $account)) { throw 'CLOUDFLARE_API_TOKEN and CLOUDFLARE_ACCOUNT_ID are missing. Start this with doppler run, or with -NoUpload.' }

if ($Setup) {
	Step 'Storage, counter and address'
	Push-Location "$PSScriptRoot\downloads"
	try {
		$env:WRANGLER_SEND_METRICS = 'false'
		$there = (Invoke-RestMethod "https://api.cloudflare.com/client/v4/accounts/$account/r2/buckets" -Headers @{ Authorization = "Bearer $token" }).result.buckets.name
		if ($there -notcontains $bucket) { Run 'npx' @('--yes', 'wrangler@4', 'r2', 'bucket', 'create', $bucket) }
		Run 'npx' @('--yes', 'wrangler@4', 'deploy')  # makes the database too, the first time
		$key = (Hash "numbers $token").Substring(0, 32)
		$key | & npx --yes wrangler@4 secret put NUMBERS_KEY
		if ($LASTEXITCODE) { throw 'The key for the numbers was not set.' }
		"[InternetShortcut]`r`nURL=$site/numbers?key=$key" | Set-Content "$out\Downloads in numbers.url"
		"The numbers open from $out\Downloads in numbers.url. Keep that link to yourself."
	} finally { Pop-Location }
	return
}

$version = [int](Select-String -Path "$root\BoardSim\core\Together.h" -Pattern 'constexpr int version = (\d+)').Matches[0].Groups[1].Value
$setupFile = "$out\Heelside-Setup-$version.exe"

if (-not $Packaged) {
	Step "Packaging version $version"
	if (git -C $root status --porcelain --untracked-files=no) { throw 'There are changes that are not committed. Friends should get a version that can be found again.' }
	$engine = (Get-ItemProperty 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.9'
	if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9').InstalledDirectory }
	$Packaged = "$out\Windows"
	if (Test-Path $Packaged) { Remove-Item -Recurse -Force $Packaged }
	Run "$engine\Engine\Build\BatchFiles\RunUAT.bat" @('BuildCookRun', "-project=$root\SnowboardCarve.uproject", '-platform=Win64', '-clientconfig=Shipping', '-build', '-cook', '-stage', '-pak', '-prereqs', '-nodebuginfo', '-archive', "-archivedirectory=$out", '-utf8output', '-unattended', '-nop4')
}

Step 'Cleaning up'
$inside = "$Packaged\SnowboardCarve"
if (Test-Path "$Packaged\SnowboardCarve.exe") { Move-Item -Force "$Packaged\SnowboardCarve.exe" "$Packaged\Heelside.exe" }
# What only we have a use for, and what is about us.
foreach ($one in "$inside\Saved", "$inside\Saved_Two", "$Packaged\Manifest_NonUFSFiles_Win64.txt", "$Packaged\Manifest_UFSFiles_Win64.txt", "$Packaged\Manifest_DebugFiles_Win64.txt", "$inside\Binaries\Win64\D3D12\x64\d3d12SDKLayers.dll") { if (Test-Path $one) { Remove-Item -Recurse -Force $one } }
Get-ChildItem $Packaged -Recurse -File | Where-Object { $_.Extension -eq '.pdb' -or $_.Name -like '*.report.md' -or $_.Name -like 'signpost*' } | Remove-Item -Force
# Only the levels that are in the repository. Others are somebody's own.
$ours = git -C $root ls-files Levels | Split-Path -Leaf
Get-ChildItem "$inside\Levels" -File | Where-Object { $ours -notcontains $_.Name } | Remove-Item -Force
foreach ($one in 'Heelside.exe', 'SnowboardCarve\AGENTS.md', 'SnowboardCarve\CLAUDE.md', 'SnowboardCarve\Levels\HOW-TO-MAKE-A-LEVEL.md', 'SnowboardCarve\BoardSim\data\mountain.bin') { if (-not (Test-Path "$Packaged\$one")) { throw "$one is missing from the package" } }
# The compiler leaves the folder it ran in inside programs, and with it a person's name. The same length keeps them whole.
$name = $env:USERNAME
$latin = [Text.Encoding]::GetEncoding(28591)
foreach ($file in Get-ChildItem $Packaged -Recurse -File | Where-Object { $_.Length -lt 1GB }) {
	$text = $latin.GetString([IO.File]::ReadAllBytes($file.FullName))
	$clean = $text
	foreach ($found in @("Users\$name", "Users/$name", "Users\\$name")) {
		foreach ($as in @($found, $latin.GetString([Text.Encoding]::Unicode.GetBytes($found)))) {
			$blank = if ($as -eq $found) { $found.Substring(0, $found.Length - $name.Length) + ('x' * $name.Length) } else { $latin.GetString([Text.Encoding]::Unicode.GetBytes($found.Substring(0, $found.Length - $name.Length) + ('x' * $name.Length))) }
			$clean = [regex]::Replace($clean, [regex]::Escape($as), $blank.Replace('$', '$$'), 'IgnoreCase')
		}
	}
	if (-not [object]::ReferenceEquals($clean, $text) -and $clean -cne $text) { [IO.File]::WriteAllBytes($file.FullName, $latin.GetBytes($clean)); "took the user name out of $($file.Name)" }
	$left = [regex]::Matches($clean, [regex]::Escape($name) + '|' + [regex]::Escape($latin.GetString([Text.Encoding]::Unicode.GetBytes($name))), 'IgnoreCase').Count
	if ($left) { Write-Warning "$($file.Name) still has the user name in it $left times. Look at it before this goes online." }
}
Write-FileList $Packaged

Step 'The installer'
$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 7\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup is missing: winget install JRSoftware.InnoSetup' }
Run $iscc @('/Qp', "/DVersion=$version", "/DSource=$Packaged", "/DOutput=$out", "$PSScriptRoot\Heelside.iss")
'{0}: {1:n0} MB' -f $setupFile, ((Get-Item $setupFile).Length / 1MB)
if ($NoUpload) { return }

Step 'Uploading'
# The storage takes the same token in another form: its id, and the SHA-256 of it.
$verified = foreach ($where in "accounts/$account/tokens/verify", 'user/tokens/verify') { try { (Invoke-RestMethod "https://api.cloudflare.com/client/v4/$where" -Headers @{ Authorization = "Bearer $token" }).result.id } catch {} }
$id = @($verified)[0]
if (-not $id) { throw 'Cloudflare does not know this token.' }
function Store($method, $name, $file) {
	# Through its input, as anybody at this computer can read a command line.
	$with = "user = `"${id}:$(Hash $token)`"`naws-sigv4 = `"aws:amz:auto:s3`"`nheader = `"x-amz-content-sha256: UNSIGNED-PAYLOAD`""
	$more = if ($file) { @('--upload-file', $file) } else { @('--request', $method) }
	$with | & "$env:WINDIR\System32\curl.exe" --config - --silent --show-error --fail --retry 3 @more "https://$account.r2.cloudflarestorage.com/$bucket/$name"
	if ($LASTEXITCODE) { throw "$method $name failed" }
}
$before = try { Invoke-RestMethod "$site/latest.json" } catch { $null }  # none the first time
if ($before -and $before.version -gt $version) { throw "Version $($before.version) is online already, which is newer." }
$file = Split-Path -Leaf $setupFile
Store 'PUT' $file $setupFile
# The name of the newest goes last, so that nobody is sent to a file that is not all there.
$previous = if ($before -and $before.file -ne $file) { $before.file } elseif ($before) { $before.previous } else { '' }
[IO.File]::WriteAllText("$out\latest.json", (@{ version = $version; file = $file; size = (Get-Item $setupFile).Length; previous = $previous } | ConvertTo-Json -Compress))
Store 'PUT' 'latest.json' "$out\latest.json"

Step 'Taking old versions away'
$stored = (Invoke-RestMethod "https://api.cloudflare.com/client/v4/accounts/$account/r2/buckets/$bucket/objects?per_page=1000" -Headers @{ Authorization = "Bearer $token" }).result
foreach ($old in $stored | Where-Object { $_.key -like 'Heelside-Setup-*.exe' -and $_.key -ne $file -and $_.key -ne $previous }) { Store 'DELETE' $old.key; "deleted $($old.key)" }

$now = Invoke-RestMethod "$site/latest.json"
if ($now.version -ne $version) { throw "The download page still hands out version $($now.version)." }
"`nVersion $version is online: $site/heelside"
