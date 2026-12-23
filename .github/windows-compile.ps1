# Compiles the tests with Microsoft's compiler, as strictly as Unreal does, without running them. It finds what g++
# lets through and the Unreal build on Windows does not. Run from a Visual Studio prompt at the repository root.
$bad = 0
# Unreal turns these into errors: names that hide other names, and unsafe mixing of bool with |.
$strict = '/we4456', '/we4457', '/we4458', '/we4459', '/we4805'
foreach ($test in Get-ChildItem BoardSim/tests/test_*.cpp) {
	if (Select-String -Quiet -Path $test.FullName -Pattern 'sys/wait.h') { continue } # needs Linux
	$said = & cl /nologo /c /std:c++20 /permissive- /EHsc /Zc:__cplusplus /D_USE_MATH_DEFINES /D_CRT_SECURE_NO_WARNINGS `
		@strict /IBoardSim/core /IBoardSim/tests "/Fo$env:RUNNER_TEMP\" $test.FullName 2>&1
	if ($LASTEXITCODE -ne 0) {
		$bad++
		$first = $said | Select-String 'error' | Select-Object -First 1
		Write-Output "::error file=BoardSim/tests/$($test.Name)::$first"
		$said | Select-String 'error' | Select-Object -First 12 | ForEach-Object { "$_" }
	} else { Write-Output "pass  $($test.BaseName)" }
}
exit [int]($bad -gt 0)
