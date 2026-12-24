# Builds snip, replaces the installed copy and opens it.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$target = Join-Path $env:LOCALAPPDATA 'Programs\snip'
$exe = Join-Path $target 'snip.exe'

cmake -S $root -B "$root\build" -G 'Visual Studio 18 2026' -A x64 | Out-Null
cmake --build "$root\build" --config Release --parallel
if ($LASTEXITCODE) { throw 'The build failed.' }
foreach ($test in 'core_tests', 'selector_tests', 'settings_tests') {
    & "$root\build\Release\$test.exe"
    if ($LASTEXITCODE) { throw 'The tests failed.' }
}

foreach ($process in Get-Process snip -ErrorAction SilentlyContinue | Where-Object Path -eq $exe) {
    Stop-Process -Id $process.Id
    $process.WaitForExit()
}
New-Item -ItemType Directory -Force $target | Out-Null
Copy-Item "$root\build\Release\snip.exe" $exe -Force
Start-Process $exe
"Installed in $exe"
