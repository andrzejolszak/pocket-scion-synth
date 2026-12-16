cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --clean-first
copy .\build\pocket_scion_synth.uf2 .\pocket_scion_synth.uf2

pause