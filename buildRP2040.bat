
@echo off
setlocal

echo.
echo ==========================================
echo Pocket SCION Synth - RP2040 BUILD
echo ==========================================

cmake -S . -B build -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DSCION_WINDOWS_BUILD=OFF

if errorlevel 1 goto error

cmake --build build --clean-first
if errorlevel 1 goto error

echo.
echo ==========================================
echo TOP 20 STACK ALLOCATIONS
echo ==========================================

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$files = Get-ChildItem build -Recurse -Filter '*.su' | Where-Object { $_.FullName -notmatch '[\\/]src[\\/]amy[\\/]src[\\/]|[\\/]pico-sdk[\\/]' };" ^
  "$entries = foreach ($f in $files) {" ^
  "  Get-Content $f.FullName | ForEach-Object {" ^
  "    $p = $_ -split '\t';" ^
  "    if ($p.Count -ge 3) {" ^
  "      [PSCustomObject]@{" ^
  "        Function = $p[0];" ^
  "        Bytes = [int]$p[1];" ^
  "        Type = $p[2];" ^
  "      }" ^
  "    }" ^
  "  }" ^
  "};" ^
  "if ($entries) {" ^
  "  $entries | Sort-Object Bytes -Descending | Select-Object -First 20 | Format-Table @{Label='Stack (bytes)';Expression={$_.Bytes}}, Type, Function -AutoSize" ^
  "} else {" ^
  "  Write-Host 'No stack usage reports found.'" ^
  "}"

if errorlevel 1 goto error

echo.
echo ==========================================
echo FIRMWARE OUTPUT
echo ==========================================

copy .\build\pocket_scion_synth.uf2 .\pocket_scion_synth.uf2
if errorlevel 1 goto error

echo.
echo ==========================================
echo BUILD COMPLETE
echo ==========================================

pause
exit /b 0

:error
echo.
echo BUILD FAILED!
pause
exit /b 1
