faust -lang cpp -cn ScionFaustOsc src/faust_osc.dsp -o src/faust_osc.h
powershell -NoProfile -Command "(Get-Content 'src/faust_osc.h') -replace '^(\s*)(ui_interface->|m->declare\()', '$1// $2' | Set-Content 'src/faust_osc.h'"

pause