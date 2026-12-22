cmake_minimum_required(VERSION 3.13)

# ============================================================
# Project configuration
# ============================================================

option(SCION_WINDOWS_BUILD "Build native Windows application" ON)

# ============================================================
# Pico SDK toolchain initialization
# IMPORTANT: Must happen BEFORE project()
# ============================================================

if(NOT SCION_WINDOWS_BUILD)

    if(NOT DEFINED PICO_SDK_PATH)
        if(DEFINED ENV{PICO_SDK_PATH})
            set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
        else()
            message(FATAL_ERROR
                "Set PICO_SDK_PATH to a Raspberry Pi Pico SDK checkout"
            )
        endif()
    endif()

    # Import SDK before project() so its ARM toolchain is selected.
    include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")

endif()

# ============================================================
# Project initialization
# ============================================================

project(pocket_scion_synth C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(AMY_SRC_DIR "${CMAKE_CURRENT_LIST_DIR}/src/amy/src")

# ============================================================
# Platform selection
# ============================================================

if(SCION_WINDOWS_BUILD)

    message(STATUS "========================================")
    message(STATUS "Building Pocket SCION for Windows")
    message(STATUS "========================================")

    if(NOT MSVC)
        message(FATAL_ERROR "Windows build requires MSVC")
    endif()

else()

    message(STATUS "========================================")
    message(STATUS "Building Pocket SCION for RP2040")
    message(STATUS "========================================")

    # Initialize Pico SDK AFTER project().
    pico_sdk_init()

    message(STATUS "ARM C compiler: ${CMAKE_C_COMPILER}")
    message(STATUS "ARM C++ compiler: ${CMAKE_CXX_COMPILER}")
    message(STATUS "ARM ASM compiler: ${CMAKE_ASM_COMPILER}")

endif()

# ============================================================
# AMY synthesizer sources
# ============================================================

set(AMY_SOURCES
    ${AMY_SRC_DIR}/algorithms.c
    ${AMY_SRC_DIR}/amy.c
    ${AMY_SRC_DIR}/envelope.c
    ${AMY_SRC_DIR}/parse.c
    ${AMY_SRC_DIR}/filters.c
    ${AMY_SRC_DIR}/oscillators.c
    ${AMY_SRC_DIR}/pcm.c
    ${AMY_SRC_DIR}/interp_partials.c
    ${AMY_SRC_DIR}/custom.c
    ${AMY_SRC_DIR}/delay.c
    ${AMY_SRC_DIR}/log2_exp2.c
    ${AMY_SRC_DIR}/patches.c
    ${AMY_SRC_DIR}/transfer.c
    ${AMY_SRC_DIR}/sequencer.c
    ${AMY_SRC_DIR}/cv_trigger.c
    ${AMY_SRC_DIR}/instrument.c
    ${AMY_SRC_DIR}/note_output.c
    ${AMY_SRC_DIR}/amy_midi.c
    ${AMY_SRC_DIR}/api.c
    ${AMY_SRC_DIR}/midi_mappings.c
    ${AMY_SRC_DIR}/i2s.c
)

# ============================================================
# Windows audio backend
# ============================================================

if(SCION_WINDOWS_BUILD)

    list(APPEND AMY_SOURCES
        ${AMY_SRC_DIR}/libminiaudio-audio.c
    )

endif()

# ============================================================
# Executable
# ============================================================

add_executable(pocket_scion_synth

    src/faust_osc.h

    src/main.c

    src/audio_i2s.c
    src/controls.c
    src/midi_uart.c
    src/raw_capture.c
    src/sensor.c
    src/sensor_math.c
    src/status_rgb.c

    src/synth.cpp

    src/usb_descriptors.c

    src/pra32-u-constants.h
    src/dsp.h
    src/oscillators.h
    src/wavetables.h

    ${AMY_SOURCES}
)

# ============================================================
# Common include directories
# ============================================================

target_include_directories(pocket_scion_synth PRIVATE

    "${CMAKE_CURRENT_LIST_DIR}/src"

    "${CMAKE_CURRENT_LIST_DIR}/src/amy/src"

    "C:/Program Files/Faust/include"

)

# ============================================================
# Windows build
# ============================================================

if(SCION_WINDOWS_BUILD)

    target_include_directories(pocket_scion_synth PRIVATE

        "${CMAKE_CURRENT_LIST_DIR}/src/portaudio/include"

        "${CMAKE_CURRENT_LIST_DIR}/src/raylib/include"

    )

    target_compile_definitions(pocket_scion_synth PRIVATE

        SCION_RGB_OUTPUT_ENABLED=1

        EMU

        _CRT_SECURE_NO_WARNINGS

    )

    target_link_libraries(pocket_scion_synth PRIVATE

        "${CMAKE_CURRENT_LIST_DIR}/src/portaudio/lib/portaudio_x64.lib"

        "${CMAKE_CURRENT_LIST_DIR}/src/raylib/lib/raylib.lib"

    )

    # Copy runtime DLLs next to the executable.

    add_custom_command(TARGET pocket_scion_synth POST_BUILD

        COMMAND ${CMAKE_COMMAND} -E copy_if_different

            "${CMAKE_CURRENT_LIST_DIR}/src/portaudio/lib/portaudio_x64.dll"

            "$<TARGET_FILE_DIR:pocket_scion_synth>"

        COMMAND ${CMAKE_COMMAND} -E copy_if_different

            "${CMAKE_CURRENT_LIST_DIR}/src/raylib/lib/raylib.dll"

            "$<TARGET_FILE_DIR:pocket_scion_synth>"

        VERBATIM

    )

    set_target_properties(pocket_scion_synth PROPERTIES

        OUTPUT_NAME "pocket_scion_synth"

        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"

    )

    if(MSVC)

        target_compile_options(pocket_scion_synth PRIVATE

            /W3

            /utf-8

        )

    endif()

# ============================================================
# RP2040 firmware build
# ============================================================

else()

    # PIO headers

    pico_generate_pio_header(pocket_scion_synth

        "${CMAKE_CURRENT_LIST_DIR}/pio/i2s_tx.pio"

    )

    pico_generate_pio_header(pocket_scion_synth

        "${CMAKE_CURRENT_LIST_DIR}/pio/rgb_tx.pio"

    )

    # Pico program metadata

    pico_set_program_name(pocket_scion_synth
        "Pocket SCION FAUST"
    )

    pico_set_program_version(pocket_scion_synth
        "2.3.0"
    )

    pico_set_program_description(pocket_scion_synth
        "Sensor-driven four-voice FAUST synthesizer"
    )

    pico_set_program_url(pocket_scion_synth
        "https://github.com/toonhuysmans/pocket-scion-synth"
    )

    # Firmware definitions

    target_compile_definitions(pocket_scion_synth PRIVATE

        SCION_RGB_OUTPUT_ENABLED=1

        PICO_ON_DEVICE=1

        PICO_RP2040=1

    )

    # Compiler warnings

    target_compile_options(pocket_scion_synth PRIVATE

        -Wall
        -Wextra
        -Wshadow
        -Wconversion

        -fstack-usage
        -Wstack-usage=1024
        -Wframe-larger-than=512

    )

    # Pico libraries

    target_link_libraries(pocket_scion_synth PRIVATE

        pico_stdlib

        pico_rand

        hardware_clocks
        hardware_dma
        hardware_gpio
        hardware_irq
        hardware_pio
        hardware_uart

        pico_multicore

        tinyusb_device

        m

    )

    pico_enable_stdio_usb(pocket_scion_synth 0)

    pico_enable_stdio_uart(pocket_scion_synth 0)

    pico_add_extra_outputs(pocket_scion_synth)

endif()

# ============================================================
# Linker map
# ============================================================

if(NOT SCION_WINDOWS_BUILD)

    target_link_options(pocket_scion_synth PRIVATE

        "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/pocket_scion_synth.map"

        "-Wl,--print-memory-usage"

    )

endif()
