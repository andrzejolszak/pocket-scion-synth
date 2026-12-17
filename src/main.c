#include <stdint.h>

#ifndef EMU
#include "audio_i2s.h"
#else
#include <stdio.h>
#include <portaudio.h>
#define AUDIO_FRAMES_PER_BUFFER 256u
#endif

#include "controls.h"

#ifndef EMU
#include "hardware/clocks.h"
#endif // !EMU

#include "midi_uart.h"

#ifndef EMU
#include "pico/stdlib.h"
#endif // !EMU

#include "raw_capture.h"
#include "sensor.h"
#include "status_rgb.h"
#include "synth.h"


static synth_t synth;
static bool usb_midi_was_mounted;

#ifdef EMU

#include "raylib.h"
#pragma comment(lib, "winmm.lib")

static PaStream* stream;
static PaError err;
void paerror(const char* e) {
    printf("PortAudio error: %s-> %s\n", e, Pa_GetErrorText(err));
    exit(1);
}

int pacb(const void* input,
    void* output,
    unsigned long frameCount,
    const PaStreamCallbackTimeInfo* timeInfo,
    PaStreamCallbackFlags statusFlags,
    void* userData) 
{
    // Important: don't exceed our fixed buffers.
    if (frameCount > 256)
        return paAbort;

    synth_render(&synth, output, frameCount);
    return paContinue;
}
#endif

static void show_program_state(void) {
    if (synth.raw_mode) {
        status_rgb_show_raw_mode();
    } else {
        status_rgb_show_program(synth_program_id(&synth),
                                synth.pitch_bend_enabled != 0u);
    }
}

static void apply_control(control_event_t event) {
    switch (event) {
        case CONTROL_SENSITIVITY_DOWN:
            synth_set_sensitivity_step(&synth, -1);
            status_rgb_show_level(STATUS_RGB_GREEN, synth.sensitivity_index, 7);
            break;
        case CONTROL_SENSITIVITY_UP:
            synth_set_sensitivity_step(&synth, 1);
            status_rgb_show_level(STATUS_RGB_GREEN, synth.sensitivity_index, 7);
            break;
        case CONTROL_MODE:
            synth_next_mode(&synth);
            show_program_state();
            break;
        case CONTROL_BANK_NEXT:
            synth_next_bank(&synth);
            show_program_state();
            break;
        case CONTROL_PITCH_BEND_TOGGLE:
            synth_toggle_pitch_bend(&synth);
            show_program_state();
            break;
        case CONTROL_MIDI_MODE_TOGGLE:
            synth_toggle_midi_mode(&synth);
            status_rgb_show_midi_mode(synth.midi_multichannel != 0u);
            break;
        case CONTROL_RAW_MODE_TOGGLE:
            synth_toggle_raw_mode(&synth);
            show_program_state();
            break;
        case CONTROL_VOLUME_DOWN:
            synth_set_volume_step(&synth, -1);
            status_rgb_show_level(STATUS_RGB_YELLOW, synth.volume_index, 11);
            break;
        case CONTROL_VOLUME_UP:
            synth_set_volume_step(&synth, 1);
            status_rgb_show_level(STATUS_RGB_YELLOW, synth.volume_index, 11);
            break;
        case CONTROL_DURATION_DOWN:
            synth_set_duration_step(&synth, -1);
            status_rgb_show_level(STATUS_RGB_CYAN, synth.duration_index, 7);
            break;
        case CONTROL_DURATION_UP:
            synth_set_duration_step(&synth, 1);
            status_rgb_show_level(STATUS_RGB_CYAN, synth.duration_index, 7);
            break;
        case CONTROL_ROOT_DOWN:
            synth_set_root_step(&synth, -1);
            status_rgb_show_level(STATUS_RGB_PURPLE,
                                  (uint8_t)(synth.root_note - 24u), 48);
            break;
        case CONTROL_ROOT_UP:
            synth_set_root_step(&synth, 1);
            status_rgb_show_level(STATUS_RGB_PURPLE,
                                  (uint8_t)(synth.root_note - 24u), 48);
            break;
        default:
            break;
    }
}

static const Color UI_BG = { 17, 19, 25, 255 };
static const Color UI_PANEL = { 27, 30, 39, 255 };
static const Color UI_BORDER = { 48, 53, 65, 255 };
static const Color UI_TEXT = { 225, 230, 240, 255 };
static const Color UI_MUTED = { 125, 135, 153, 255 };
static const Color UI_ACCENT = { 95, 190, 255, 255 };
static const Color UI_GREEN = { 100, 220, 160, 255 };
static const Color UI_ORANGE = { 255, 175, 95, 255 };

static bool ui_button(int x, int y, int w, int h,
    const char* label, bool active)
{
    Vector2 mouse = GetMousePosition();

    Rectangle r = { (float)x, (float)y, (float)w, (float)h };

    bool hover = CheckCollisionPointRec(mouse, r);

    Color bg = active ? (Color) { 48, 83, 112, 255 } : UI_PANEL;

    if (hover)
        bg = active ? (Color) { 60, 105, 140, 255 }
    : (Color) { 45, 51, 65, 255 };

    DrawRectangleRounded(r, 0.18f, 6, bg);
    DrawRectangleRoundedLines(r, 0.18f, 6, UI_BORDER);

    int font = 16;
    int tw = MeasureText(label, font);

    DrawText(label,
        x + (w - tw) / 2,
        y + (h - font) / 2,
        font, UI_TEXT);

    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void ui_panel(int x, int y, int w, int h,
    const char* title)
{
    Rectangle r = { (float)x, (float)y, (float)w, (float)h };

    DrawRectangleRounded(r, 0.035f, 8, UI_PANEL);
    DrawRectangleRoundedLines(r, 0.035f, 8, UI_BORDER);

    DrawText(title, x + 16, y + 12, 17, UI_ACCENT);
    DrawLine(x + 16, y + 39, x + w - 16, y + 39, UI_BORDER);
}

static void ui_value(int x, int y, const char* label,
    unsigned value, unsigned max_value,
    Color color)
{
    char text[64];

    snprintf(text, sizeof(text), "%s  %u / %u",
        label, value, max_value);

    DrawText(text, x, y, 15, UI_TEXT);

    float ratio = max_value
        ? (float)value / (float)max_value
        : 0.0f;

    DrawRectangle(x, y + 24, 200, 7, UI_BORDER);
    DrawRectangle(x, y + 24, (int)(200 * ratio), 7, color);
}

static float sensor_slider = 0.0f;
static bool sensor_dragging = false;

#define SENSOR_SLIDER_MAX 100.0f

static float draw_sensor_slider(int x, int y, int width, int height)
{
    const int knob_height = 22;
    const int track_x = x + width / 2 - 4;
    const int track_height = height - knob_height;

    Vector2 mouse = GetMousePosition();

    Rectangle track = {
        (float)track_x,
        (float)y,
        8,
        (float)track_height
    };

    Rectangle knob = {
        (float)(track_x - 12),
        (float)(y + sensor_slider / SENSOR_SLIDER_MAX * track_height),
        32,
        knob_height
    };

    bool hovered = CheckCollisionPointRec(mouse, knob);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, track))
    {
        sensor_dragging = true;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        sensor_dragging = false;
    }

    if (sensor_dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        float position = mouse.y - y - knob_height / 2;

        if (position < 0)
            position = 0;

        if (position > track_height)
            position = (float)track_height;

        sensor_slider =
            position / track_height * SENSOR_SLIDER_MAX;
    }
    else
    {
        // Spring back to the top.
        sensor_slider -= sensor_slider * 8.0f * GetFrameTime();

        if (sensor_slider < 0.1f)
            sensor_slider = 0.0f;
    }

    // Track
    DrawRectangleRounded(
        (Rectangle) {
        (float)track_x, (float)y, 8, (float)track_height
    },
        0.5f, 4, UI_BORDER
    );

    // Filled track
    DrawRectangle(
        track_x,
        y,
        8,
        (int)(sensor_slider / SENSOR_SLIDER_MAX * track_height),
        UI_ACCENT
    );

    // Knob
    knob.y = y + sensor_slider / SENSOR_SLIDER_MAX * track_height;

    DrawRectangleRounded(
        knob, 0.3f, 6,
        (hovered || sensor_dragging) ? UI_ACCENT : UI_TEXT
    );

    return sensor_slider / SENSOR_SLIDER_MAX;
}

#define LED_COUNT 9

static void draw_leds(void)
{
    uint8_t pixels[9][3];

    status_rgb_get_pixels(pixels);

    const float spacing = 30.0f;
    const float radius = 9.0f;

    const Vector2 center = { 400.0f, 300.0f };

    for (int i = 0; i < 9; ++i) {
        int distance = abs(i - 4);

        Vector2 pos = {
            center.x + (i < 4 ? -1.0f : 1.0f)
                         * distance * spacing,
            center.y
        };

        if (i == 4) {
            pos.x = center.x;
        }

        Color color = {
            (unsigned char)(pixels[i][0] * 255 / 100),
            (unsigned char)(pixels[i][1] * 255 / 100),
            (unsigned char)(pixels[i][2] * 255 / 100),
            255
        };

        DrawCircleV(pos, radius * 2.0f,
            Fade(color, 0.20f));

        DrawCircleV(pos, radius, color);
    }

    DrawText("9 RGB PIXELS", 350, 370, 16, GRAY);
}

static void draw_edge_sparkline(int x, int y, int width, int height)
{
    DrawText("EDGE QUEUE", x, y, 12, UI_MUTED);

    for (int i = 1; i < EDGE_QUEUE_SIZE; i++) {
        float x1 = x + (float)(i - 1) / EDGE_QUEUE_SIZE * width;
        float x2 = x + (float)i / EDGE_QUEUE_SIZE * width;

        float v1 = edge_queue[i - 1] % height;
        float v2 = edge_queue[i] % height;

        DrawLine(x1, y + 20 + height - v1,
            x2, y + 20 + height - v2,
            UI_ACCENT);
    }
}

void draw_ui(void)
{
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    int margin = 24;
    int gap = 16;

    BeginDrawing();
    ClearBackground(UI_BG);

    // HEADER
    DrawText("POCKET SCION", margin, 18, 27, UI_TEXT);
    DrawText("GENERATIVE SYNTHESIZER",
        margin, 50, 12, UI_MUTED);

    DrawLine(margin, 76, w - margin, 76, UI_BORDER);

    DrawText(synth.raw_mode ? "RAW OUTPUT" : "SYNTH ACTIVE",
        w - 210, 28, 16,
        synth.raw_mode ? UI_ORANGE : UI_GREEN);

    // PANEL GEOMETRY
    int col = (w - margin * 2 - gap) / 2;
    int left = margin;
    int right = margin + col + gap;
    int top = 96;

    // PATCH PANEL
    ui_panel(left, top, col, 165, "PATCH");

    char text[80];

    snprintf(text, sizeof(text), "BANK %u    PATCH %u",
        synth.bank_index + 1,
        synth.program_index + 1);

    DrawText(text, left + 18, top + 55, 24, UI_TEXT);

    if (ui_button(left + 18, top + 105, 125, 40,
        "NEXT PATCH", false))
    {
        synth_next_mode(&synth);
        show_program_state();
    }

    if (ui_button(left + 153, top + 105, 125, 40,
        "NEXT BANK", false))
    {
        synth_next_bank(&synth);
        show_program_state();
    }

    // PERFORMANCE PANEL
    ui_panel(right, top, col, 165, "PERFORMANCE");

    unsigned voices = 0;

    for (unsigned i = 0; i < SYNTH_VOICE_COUNT; i++)
        if (synth.notes[i].active)
            voices++;

    snprintf(text, sizeof(text), "VOICES   %u / %u",
        voices, SYNTH_VOICE_COUNT);

    DrawText(text, right + 18, top + 58, 20, UI_TEXT);

    snprintf(text, sizeof(text), "NOTES PLAYED   %lu",
        (unsigned long)synth.note_on_counter);

    DrawText(text, right + 18, top + 95, 16, UI_MUTED);

    // SYNTH CONTROLS
    int controls_y = top + 185;

    ui_panel(left, controls_y, col, 240, "SYNTH CONTROLS");

    int bx = left + 18;
    int by = controls_y + 58;

    DrawText("SENSITIVITY", bx, by, 15, UI_MUTED);

    snprintf(text, sizeof(text), "%u / 7",
        synth.sensitivity_index);

    DrawText(text, left + col - 90, by, 16, UI_TEXT);

    if (ui_button(bx, by + 27, 65, 35, "-", false))
        apply_control(CONTROL_SENSITIVITY_DOWN);

    if (ui_button(bx + 75, by + 27, 65, 35, "+", false))
        apply_control(CONTROL_SENSITIVITY_UP);

    by += 83;

    DrawText("VOLUME", bx, by, 15, UI_MUTED);

    snprintf(text, sizeof(text), "%u / 11",
        synth.volume_index);

    DrawText(text, left + col - 90, by, 16, UI_TEXT);

    if (ui_button(bx, by + 27, 65, 35, "-", false))
        apply_control(CONTROL_VOLUME_DOWN);

    if (ui_button(bx + 75, by + 27, 65, 35, "+", false))
        apply_control(CONTROL_VOLUME_UP);

    // MUSICAL CONTROLS
    ui_panel(right, controls_y, col, 240, "MUSICAL SETTINGS");

    bx = right + 18;
    by = controls_y + 58;

    snprintf(text, sizeof(text), "ROOT NOTE   %u",
        synth.root_note);

    DrawText(text, bx, by, 15, UI_TEXT);

    if (ui_button(bx, by + 27, 65, 35, "-", false))
        apply_control(CONTROL_ROOT_DOWN);

    if (ui_button(bx + 75, by + 27, 65, 35, "+", false))
        apply_control(CONTROL_ROOT_UP);

    by += 83;

    snprintf(text, sizeof(text), "DURATION   %u / 7",
        synth.duration_index);

    DrawText(text, bx, by, 15, UI_TEXT);

    if (ui_button(bx, by + 27, 65, 35, "-", false))
        apply_control(CONTROL_DURATION_DOWN);

    if (ui_button(bx + 75, by + 27, 65, 35, "+", false))
        apply_control(CONTROL_DURATION_UP);

    // MODES
    int modes_y = controls_y + 260;

    ui_panel(left, modes_y, w - margin * 2, 115,
        "MODES");

    int mw = (w - margin * 2 - 72) / 4;

    if (ui_button(left + 18, modes_y + 55, mw, 40,
        synth.pitch_bend_enabled ? "PITCH BEND ON" : "PITCH BEND OFF",
        synth.pitch_bend_enabled != 0))
    {
        apply_control(CONTROL_PITCH_BEND_TOGGLE);
    }

    if (ui_button(left + 36 + mw, modes_y + 55, mw, 40,
        synth.midi_multichannel ? "MULTI MIDI" : "SINGLE MIDI",
        synth.midi_multichannel != 0))
    {
        apply_control(CONTROL_MIDI_MODE_TOGGLE);
    }

    if (ui_button(left + 54 + mw * 2, modes_y + 55, mw, 40,
        synth.raw_mode ? "RAW ON" : "RAW OFF",
        synth.raw_mode != 0))
    {
        apply_control(CONTROL_RAW_MODE_TOGGLE);
    }

    if (ui_button(left + 72 + mw * 3, modes_y + 55, mw, 40,
        "RESET DISPLAY", false))
    {
        show_program_state();
    }

    // SENSOR MONITOR
    int sensor_y = modes_y + 135;

    ui_panel(left, sensor_y, w - margin * 2, 260,
        "LIVE SENSOR");

    DrawText("MANUAL SENSOR INPUT",
        left + 30, sensor_y + 55, 15, UI_MUTED);

    float manual_sensor = draw_sensor_slider(
        left + 100,
        sensor_y + 90,
        40,
        155
    );

    if (manual_sensor > 0 && (int32_t)(manual_sensor * 100.0f) % 2 == 0) {
        sensor_gpio_irq_emu();
    }

    DrawText(TextFormat("INPUT: %d%%",
        (int)(manual_sensor * 100)),
        left + 30, sensor_y + 65, 18, UI_TEXT);

    ui_value(left + 220, sensor_y + 75,
        "EXPRESSION",
        (unsigned)(synth.sensor_expression * 100.0f),
        100, UI_GREEN);

    ui_value(left + 460, sensor_y + 75,
        "PROXIMITY",
        (unsigned)(synth.sensor_proximity * 100.0f),
        100, UI_ACCENT);

    // RHYTHM
    int rhythm_y = sensor_y + 280;

    ui_panel(left, rhythm_y, w - margin * 2, 105,
        "EUCLIDEAN RHYTHM");

    for (int lane = 0; lane < 3; lane++)
    {
        int x = left + 30 + lane * 220;

        snprintf(text, sizeof(text), "LANE %d", lane + 1);

        DrawText(text, x, rhythm_y + 53, 14, UI_MUTED);

        snprintf(text, sizeof(text), "%u / %u",
            synth.euclid_pulses[lane],
            synth.euclid_steps[lane]);

        DrawText(text, x + 85, rhythm_y + 51,
            17, UI_TEXT);
    }

    draw_leds();

    draw_edge_sparkline(30, 850, 500, 60);

    DrawText(
        TextFormat("INTERVAL COUNT: %u", (unsigned)interval_count),
        margin, h - 24, 11, UI_MUTED
    );

    EndDrawing();
}


int main(void) {
#ifndef EMU
    set_sys_clock_khz(153600u, true);
#endif
    synth_init(&synth);
    controls_init();
    midi_uart_init();
    synth_sync_midi(&synth);
    sensor_init();
#ifndef EMU
    audio_i2s_init();
#endif // !EMU
    raw_capture_init();
    status_rgb_init();
    show_program_state();

#ifdef EMU
    if (Pa_Initialize() != paNoError)
        paerror("init");
    //		wavfile = fopen("out.wav", "wb");
    err = Pa_OpenDefaultStream(&stream, 0, 2, paInt16, SYNTH_SAMPLE_RATE , AUDIO_FRAMES_PER_BUFFER, pacb, NULL);

    err = Pa_StartStream(stream);
    if (err != paNoError)
        paerror("start");

    InitWindow(1100, 1100, "Pocket Scion Synth");
    SetTargetFPS(60);
#endif


    for (;;) {
        midi_service();
        bool usb_midi_is_mounted = midi_usb_mounted();
        if (usb_midi_is_mounted && !usb_midi_was_mounted) {
            synth_sync_midi(&synth);
        }
        usb_midi_was_mounted = usb_midi_is_mounted;

#ifndef EMU
        uint32_t *audio_frames;
        if (audio_i2s_take_buffer(&audio_frames)) {
            synth_render(&synth, audio_frames, AUDIO_FRAMES_PER_BUFFER);
            audio_i2s_submit_buffer(audio_frames);
            continue;
        }
#endif
        sensor_service();
        synth_service(&synth);
        apply_control(controls_poll());

        sensor_stats_t stats;
        if (sensor_take_window(&stats, synth_sensitivity(&synth))) {
            synth_sensor_window(&synth, &stats);
        }

        uint8_t active_voices = 0;
        for (unsigned i = 0; i < SYNTH_VOICE_COUNT; ++i) {
            if (synth.notes[i].active) ++active_voices;
        }
        uint8_t rhythm_density = 0;
        for (unsigned i = 0; i < 3u; ++i) {
            rhythm_density = (uint8_t)(rhythm_density + synth.euclid_pulses[i]);
        }
        uint8_t pending_ratchets = 0;
        for (unsigned i = 0; i < SYNTH_RATCHET_EVENT_COUNT; ++i) {
            if (synth.ratchets[i].active) ++pending_ratchets;
        }
        status_rgb_service(synth_program_id(&synth),
                           synth.pitch_bend_enabled != 0u,
                           synth.raw_mode != 0u,
                           synth.sensor_expression, synth.sensor_proximity,
                           active_voices, rhythm_density, pending_ratchets,
                           synth.note_on_counter,
                           synth.ratchet_fire_counter,
                           synth.visual_amp_envelope, synth.visual_lfo);

#ifndef EMU
        tight_loop_contents();
#else

        if (WindowShouldClose())
        {
            CloseWindow();
            return;
        }

        draw_ui();
#endif
    }
}