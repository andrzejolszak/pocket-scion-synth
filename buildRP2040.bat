cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSCION_WINDOWS_BUILD=OFF
cmake --build build --clean-first
copy .\build\pocket_scion_synth.uf2 .\pocket_scion_synth.uf2

@echo off

set ELF=build\pocket_scion_synth.elf

for /f "tokens=1,2,3" %%a in ('arm-none-eabi-size %ELF% ^| findstr /v text') do (
    set TEXT=%%a
    set DATA=%%b
    set BSS=%%c
)

set /a RAM_USED=DATA+BSS
set /a RAM_AVAILABLE=270336-RAM_USED

echo.
echo ===== RP2040 RAM USAGE =====
echo Total SRAM:     270336 bytes
echo Static RAM:     %RAM_USED% bytes
echo Available RAM:  %RAM_AVAILABLE% bytes

pause