# Writes the list of everything in a packaged game that the installer reads, see Heelside.iss.
function Write-FileList($game) {
	$game = (Resolve-Path $game).Path.TrimEnd('\')
	$lines = Get-ChildItem $game -Recurse -File -Force | Where-Object { $_.FullName -ne "$game\files.txt" } | Sort-Object FullName | ForEach-Object {
		(Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower() + ' ' + $_.FullName.Substring($game.Length + 1)
	}
	[IO.File]::WriteAllLines("$game\files.txt", [string[]]$lines)
}
