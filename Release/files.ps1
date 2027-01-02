# Writes the list of everything in a packaged game that the installer reads, see Heelside.iss.
function Write-FileList($game) {
	$game = (Resolve-Path $game).Path.TrimEnd('\')
	$lines = Get-ChildItem $game -Recurse -File -Force | Where-Object { $_.FullName -ne "$game\files.txt" } | Sort-Object FullName | ForEach-Object {
		(Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower() + ' ' + $_.FullName.Substring($game.Length + 1)
	}
	[IO.File]::WriteAllLines("$game\files.txt", [string[]]$lines)
}

# The compiler leaves the folder it ran in inside programs, and with it a person's name. This puts as many x's there, and
# says how often the name is left. `except` are words that have it in them and are meant to be there. Compared byte by
# byte: PowerShell's own -eq and -ne pass over zero bytes, which are half of every text in Windows' programs.
function Hide-Name($path, $name, $except = @()) {
	$latin = [Text.Encoding]::GetEncoding(28591)
	$wide = { param($words) $latin.GetString([Text.Encoding]::Unicode.GetBytes($words)) }
	$text = $latin.GetString([IO.File]::ReadAllBytes($path))
	$clean = $text
	foreach ($before in 'Users\', 'Users/', 'Users\\') {
		$found = $before + $name
		$blank = $before + ('x' * $name.Length)
		$clean = [regex]::Replace($clean, [regex]::Escape($found), $blank, 'IgnoreCase, CultureInvariant')
		$clean = [regex]::Replace($clean, [regex]::Escape((& $wide $found)), (& $wide $blank), 'IgnoreCase, CultureInvariant')
	}
	if ($clean.Length -ne $text.Length) { throw "$path would change its length" }
	if (-not [string]::Equals($clean, $text, [StringComparison]::Ordinal)) {
		[IO.File]::WriteAllBytes($path, $latin.GetBytes($clean))
		Write-Host "took the user name out of $(Split-Path -Leaf $path)"
	}
	foreach ($word in $except) { $clean = $clean.Replace($word, '').Replace((& $wide $word), '') }
	return [regex]::Matches($clean, [regex]::Escape($name) + '|' + [regex]::Escape((& $wide $name)), 'IgnoreCase, CultureInvariant').Count
}
