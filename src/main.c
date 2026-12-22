
#include <stdint.h>

#ifndef EMU
#include "audio_i2s.h"

#include "amy.h"

#else
#include <stdio.h>
#include <stdlib.h>
#include <portaudio.h>
#include <math.h>
#define AUDIO_FRAMES_PER_BUFFER 256u
#include "amy.h"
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

static ssynth_t ssynth;
static bool usb_midi_was_mounted;

#ifdef EMU

#include "raylib.h"
#pragma comment(lib, "winmm.lib")
static PaStream* stream;
static PaError err;

/* Photograph */
static Texture2D synth_texture;
static float synth_scale;
static Vector2 synth_offset;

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
    if (frameCount > 256)
        return paAbort;

    synth_render(&ssynth, output, frameCount);
    return paContinue;
}
#endif

static void show_program_state(void) {
    if (ssynth.raw_mode) {
        status_rgb_show_raw_mode();
    }
    else {
        status_rgb_show_program(synth_program_id(&ssynth),
            ssynth.pitch_bend_enabled != 0u);
    }
}

static void apply_control(control_event_t event) {
    switch (event) {
    case CONTROL_SENSITIVITY_DOWN:
        synth_set_sensitivity_step(&ssynth, -1);
        status_rgb_show_level(STATUS_RGB_GREEN, ssynth.sensitivity_index, 7);
        break;
    case CONTROL_SENSITIVITY_UP:
        synth_set_sensitivity_step(&ssynth, 1);
        status_rgb_show_level(STATUS_RGB_GREEN, ssynth.sensitivity_index, 7);
        break;
    case CONTROL_MODE:
        synth_next_mode(&ssynth);
        show_program_state();
        break;
    case CONTROL_BANK_NEXT:
        synth_next_bank(&ssynth);
        show_program_state();
        break;
    case CONTROL_PITCH_BEND_TOGGLE:
        synth_toggle_pitch_bend(&ssynth);
        show_program_state();
        break;
    case CONTROL_MIDI_MODE_TOGGLE:
        synth_toggle_midi_mode(&ssynth);
        status_rgb_show_midi_mode(ssynth.midi_multichannel != 0u);
        break;
    case CONTROL_RAW_MODE_TOGGLE:
        synth_toggle_raw_mode(&ssynth);
        show_program_state();
        break;
    case CONTROL_VOLUME_DOWN:
        synth_set_volume_step(&ssynth, -1);
        status_rgb_show_level(STATUS_RGB_YELLOW, ssynth.volume_index, 11);
        break;
    case CONTROL_VOLUME_UP:
        synth_set_volume_step(&ssynth, 1);
        status_rgb_show_level(STATUS_RGB_YELLOW, ssynth.volume_index, 11);
        break;
    case CONTROL_DURATION_DOWN:
        synth_set_duration_step(&ssynth, -1);
        status_rgb_show_level(STATUS_RGB_CYAN, ssynth.duration_index, 7);
        break;
    case CONTROL_DURATION_UP:
        synth_set_duration_step(&ssynth, 1);
        status_rgb_show_level(STATUS_RGB_CYAN, ssynth.duration_index, 7);
        break;
    case CONTROL_ROOT_DOWN:
        synth_set_root_step(&ssynth, -1);
        status_rgb_show_level(STATUS_RGB_PURPLE,
            (uint8_t)(ssynth.root_note - 24u), 48);
        break;
    case CONTROL_ROOT_UP:
        synth_set_root_step(&ssynth, 1);
        status_rgb_show_level(STATUS_RGB_PURPLE,
            (uint8_t)(ssynth.root_note - 24u), 48);
        break;
    default:
        break;
    }
}

#ifdef EMU

static const Color UI_BG = { 17, 19, 25, 255 };
static const Color UI_TEXT = { 225, 230, 240, 255 };
static const Color UI_MUTED = { 125, 135, 153, 255 };
static const Color UI_ACCENT = { 95, 190, 255, 255 };
static const Color UI_GREEN = { 100, 220, 160, 255 };
static const Color UI_ORANGE = { 255, 175, 95, 255 };

/* Convert photograph coordinates to screen coordinates.
   Photograph dimensions: 1024 x 704. */

static Vector2 image_to_screen(float x, float y)
{
    return (Vector2) {
        synth_offset.x + x * synth_scale,
            synth_offset.y + y * synth_scale
    };
}

static int image_coord(float value)
{
    return (int)(value * synth_scale);
}

/* Photograph buttons.
   Holding Shift allows click-drag multipress across controls. */

static bool photo_button(float x, float y,
    float radius, Color highlight)
{
    Vector2 center = image_to_screen(x, y);
    Vector2 mouse = GetMousePosition();

    float r = radius * synth_scale;

    bool hover = CheckCollisionPointCircle(mouse, center, r);

    bool shift =
        IsKeyDown(KEY_LEFT_SHIFT) ||
        IsKeyDown(KEY_RIGHT_SHIFT);

    DrawCircleV(center, r, Fade(highlight, 0.12f));

    DrawCircleLines(
        (int)center.x,
        (int)center.y,
        r,
        Fade(highlight, 0.70f)
    );

    if (hover) {
        DrawCircleV(center, r, Fade(highlight, 0.35f));

        DrawCircleLines(
            (int)center.x,
            (int)center.y,
            r + 5.0f * synth_scale,
            highlight
        );
    }

    if (shift)
        return hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

/* Sensor graph */

#define SENSOR_GRAPH_SAMPLES 100

static float sensor_expression_history[SENSOR_GRAPH_SAMPLES];
static float sensor_proximity_history[SENSOR_GRAPH_SAMPLES];

static unsigned sensor_graph_index = 0;
static unsigned sensor_graph_count = 0;

static void draw_sensor_graph(void)
{
    /* Moved lower: original photograph coordinates. */
    Vector2 origin = image_to_screen(80, 485);

    float width = 250 * synth_scale;
    float height = 65 * synth_scale;

    sensor_expression_history[sensor_graph_index] =
        ssynth.sensor_expression;

    sensor_proximity_history[sensor_graph_index] =
        ssynth.sensor_proximity;

    sensor_graph_index =
        (sensor_graph_index + 1) % SENSOR_GRAPH_SAMPLES;

    if (sensor_graph_count < SENSOR_GRAPH_SAMPLES)
        sensor_graph_count++;

    Rectangle graph = {
        origin.x, origin.y, width, height
    };

    DrawRectangleRec(graph, Fade(BLACK, 0.65f));
    DrawRectangleLinesEx(graph, 1.0f, UI_MUTED);

    DrawText(
        "SENSOR ACTIVITY",
        (int)origin.x,
        (int)(origin.y - 17 * synth_scale),
        image_coord(12),
        UI_TEXT
    );

    for (int i = 1; i < 4; i++) {
        float gy = origin.y + height * i / 4.0f;

        DrawLine(
            (int)origin.x,
            (int)gy,
            (int)(origin.x + width),
            (int)gy,
            Fade(UI_MUTED, 0.3f)
        );
    }

    for (unsigned i = 1; i < sensor_graph_count; i++) {
        unsigned previous =
            (sensor_graph_index + SENSOR_GRAPH_SAMPLES
                - sensor_graph_count + i - 1)
            % SENSOR_GRAPH_SAMPLES;

        unsigned current = (previous + 1) % SENSOR_GRAPH_SAMPLES;

        float x1 = origin.x + width * (i - 1) /
            (float)(SENSOR_GRAPH_SAMPLES - 1);

        float x2 = origin.x + width * i /
            (float)(SENSOR_GRAPH_SAMPLES - 1);

        float e1 = origin.y + height -
            sensor_expression_history[previous] * height;

        float e2 = origin.y + height -
            sensor_expression_history[current] * height;

        float p1 = origin.y + height -
            sensor_proximity_history[previous] * height;

        float p2 = origin.y + height -
            sensor_proximity_history[current] * height;

        DrawLineEx(
            (Vector2) {
            x1, e1
        },
            (Vector2) {
            x2, e2
        },
            2.0f * synth_scale,
            UI_GREEN
        );

        DrawLineEx(
            (Vector2) {
            x1, p1
        },
            (Vector2) {
            x2, p2
        },
            2.0f * synth_scale,
            UI_ACCENT
        );
    }

    DrawText(
        "EXPRESSION",
        (int)origin.x,
        (int)(origin.y + height + 4 * synth_scale),
        image_coord(10),
        UI_GREEN
    );

    DrawText(
        "PROXIMITY",
        (int)(origin.x + 115 * synth_scale),
        (int)(origin.y + height + 4 * synth_scale),
        image_coord(10),
        UI_ACCENT
    );
}

/* Shift / multipress indicator */

static void draw_multipress_indicator(void)
{
    bool shift =
        IsKeyDown(KEY_LEFT_SHIFT) ||
        IsKeyDown(KEY_RIGHT_SHIFT);

    /* Moved higher. */
    Vector2 pos = image_to_screen(720, 5);

    Color color = shift ? UI_GREEN : UI_MUTED;

    Rectangle r = {
        pos.x, pos.y,
        190 * synth_scale,
        32 * synth_scale
    };

    DrawRectangleRounded(
        r, 0.25f, 6,
        Fade(color, shift ? 0.35f : 0.12f)
    );

    DrawRectangleRoundedLines(r, 0.25f, 6, color);

    DrawText(
        shift ? "MULTIPRESS ACTIVE" : "HOLD SHIFT: MULTIPRESS",
        (int)(pos.x + 8 * synth_scale),
        (int)(pos.y + 9 * synth_scale),
        image_coord(11),
        color
    );
}

/* Sensor slider */

static float sensor_slider = 0.0f;
static bool sensor_dragging = false;

#define SENSOR_SLIDER_MAX 100.0f

static float draw_sensor_slider(int x, int y, int width, int height)
{
    const int knob_height = image_coord(22);
    const int track_x = x + width / 2 - image_coord(4);
    const int track_width = image_coord(8);
    const int track_height = height - knob_height;

    Vector2 mouse = GetMousePosition();

    Rectangle track = {
        (float)track_x,
        (float)y,
        (float)track_width,
        (float)track_height
    };

    Rectangle knob = {
        (float)(track_x - image_coord(12)),
        (float)(y + sensor_slider / SENSOR_SLIDER_MAX * track_height),
        (float)image_coord(32),
        (float)knob_height
    };

    bool hovered = CheckCollisionPointRec(mouse, knob);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, track))
    {
        sensor_dragging = true;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        sensor_dragging = false;

    if (sensor_dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        float position = mouse.y - y - knob_height / 2;

        if (position < 0)
            position = 0;

        if (position > track_height)
            position = (float)track_height;

        sensor_slider =
            position / track_height * SENSOR_SLIDER_MAX;
    }
    else {
        sensor_slider -= sensor_slider * 8.0f * GetFrameTime();

        if (sensor_slider < 0.1f)
            sensor_slider = 0.0f;
    }

    DrawRectangleRounded(
        track, 0.5f, 4, UI_MUTED
    );

    DrawRectangle(
        track_x,
        y,
        track_width,
        (int)(sensor_slider / SENSOR_SLIDER_MAX * track_height),
        UI_ACCENT
    );

    knob.y = y + sensor_slider / SENSOR_SLIDER_MAX * track_height;

    DrawRectangleRounded(
        knob, 0.3f, 6,
        (hovered || sensor_dragging) ? UI_ACCENT : UI_TEXT
    );

    return sensor_slider / SENSOR_SLIDER_MAX;
}

/* RGB LEDs */

#define LED_COUNT 9

/* RGB LEDs - vertical arrangement */

#define LED_COUNT 9

static void draw_leds(void)
{
    uint8_t pixels[LED_COUNT][3];

    status_rgb_get_pixels(pixels);

    const float spacing = 30.0f * synth_scale;
    const float radius = 9.0f * synth_scale;

    /* Center of the vertical LED column */
    const Vector2 center = image_to_screen(270.0f, 220.0f);

    for (int i = 0; i < LED_COUNT; ++i) {

        Vector2 pos = {
            center.x,
            center.y + (i - 4) * spacing
        };

        Color color = {
            (unsigned char)(pixels[i][0] * 255 / 100),
            (unsigned char)(pixels[i][1] * 255 / 100),
            (unsigned char)(pixels[i][2] * 255 / 100),
            255
        };

        /* LED glow */
        DrawCircleV(
            pos,
            radius * 2.0f,
            Fade(color, 0.20f)
        );

        /* LED body */
        DrawCircleV(
            pos,
            radius,
            color
        );

        /* Subtle outline */
        DrawCircleLines(
            (int)pos.x,
            (int)pos.y,
            radius,
            Fade(WHITE, 0.25f)
        );
    }
}

/* Photograph-based GUI */

void draw_ui(void)
{
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    BeginDrawing();
    ClearBackground(BLACK);

    /* Fit photograph while preserving aspect ratio. */

    float sx = (float)w / 1024.0f;
    float sy = (float)h / 704.0f;

    synth_scale = fminf(sx, sy);

    synth_offset.x = (w - 1024.0f * synth_scale) / 2.0f;
    synth_offset.y = (h - 704.0f * synth_scale) / 2.0f;

    if (synth_texture.id != 0) {
        Rectangle source = {
            0, 0,
            (float)synth_texture.width,
            (float)synth_texture.height
        };

        Rectangle destination = {
            synth_offset.x,
            synth_offset.y,
            1024.0f * synth_scale,
            704.0f * synth_scale
        };

        DrawTexturePro(
            synth_texture,
            source,
            destination,
            (Vector2) {
            0, 0
        },
            0.0f,
            WHITE
        );
    }

    /* VOLUME BUTTONS */

    if (photo_button(605, 174, 15, UI_ORANGE))
        apply_control(CONTROL_VOLUME_UP);

    if (photo_button(605, 241, 15, UI_ORANGE))
        apply_control(CONTROL_VOLUME_DOWN);

    /* SENSITIVITY BUTTONS */

    if (photo_button(960, 174, 15, UI_GREEN))
        apply_control(CONTROL_SENSITIVITY_UP);

    if (photo_button(960, 241, 15, UI_GREEN))
        apply_control(CONTROL_SENSITIVITY_DOWN);

    /* INSTRUMENT MODE */

    if (photo_button(929, 392, 15, UI_ACCENT))
        apply_control(CONTROL_MODE);

    /* RAW OUTPUT BUTTON - moved higher */

    Vector2 raw_pos = image_to_screen(650, 355);

    if (photo_button(650, 355, 22,
        ssynth.raw_mode ? UI_ORANGE : UI_ACCENT))
    {
        apply_control(CONTROL_RAW_MODE_TOGGLE);
    }

    DrawText(
        ssynth.raw_mode ? "RAW OUTPUT ON" : "RAW OUTPUT",
        (int)(raw_pos.x - 55 * synth_scale),
        (int)(raw_pos.y + 28 * synth_scale),
        image_coord(12),
        ssynth.raw_mode ? UI_ORANGE : UI_TEXT
    );

    /* RGB LEDS - moved up and left */

    draw_leds();

    /* SENSOR GRAPH - moved lower */

    draw_sensor_graph();

    /* SENSOR SLIDER - moved lower */

    Vector2 slider_pos = image_to_screen(105, 575);

    float manual_sensor = draw_sensor_slider(
        (int)slider_pos.x,
        (int)slider_pos.y,
        image_coord(40),
        image_coord(115)
    );

    DrawText(
        TextFormat("MANUAL INPUT %d%%",
            (int)(manual_sensor * 100)),
        (int)(slider_pos.x + 35 * synth_scale),
        (int)(slider_pos.y + 10 * synth_scale),
        image_coord(12),
        UI_ACCENT
    );

    if (manual_sensor > 0 &&
        (int32_t)(manual_sensor * 100.0f) % 2 == 0)
    {
        sensor_gpio_irq_emu();
    }

    /* SHIFT INDICATOR - moved higher */

    draw_multipress_indicator();

    EndDrawing();
}

#endif

int main(void) {
#ifndef EMU
    set_sys_clock_khz(153600u, true);
#endif
    synth_init(&ssynth);
    controls_init();
    midi_uart_init();
    synth_sync_midi(&ssynth);
    sensor_init();
#ifndef EMU
    audio_i2s_init();
#endif // !EMU
    raw_capture_init();
    status_rgb_init();
    show_program_state();

    // AMY setup
    amy_config_t config = amy_default_config();
    config.audio = AMY_AUDIO_IS_NONE;
    config.midi = AMY_MIDI_IS_NONE;
    amy_start(config);

    // Configure oscillator 0
    amy_event e = amy_default_event();

    e.osc = 0;
    e.wave = SINE;
    e.freq_coefs[COEF_CONST] = 440.0f;
    e.velocity = 1.0f;

    amy_add_event(&e);

#ifdef EMU
    if (Pa_Initialize() != paNoError)
        paerror("init");

    //      wavfile = fopen("out.wav", "wb");
    err = Pa_OpenDefaultStream(&stream, 0, 2, paInt16,
        SYNTH_SAMPLE_RATE, AUDIO_FRAMES_PER_BUFFER, pacb, NULL);

    err = Pa_StartStream(stream);
    if (err != paNoError)
        paerror("start");

    InitWindow(1100, 1100, "Pocket Scion Synth");
    SetTargetFPS(60);

    /* Load photograph */

    synth_texture = LoadTexture("./../../..//../assets/pocket_scion.png");

    if (synth_texture.id == 0) {
        printf("WARNING: Could not load assets/pocket_scion.png\n");
    }
    else {
        SetTextureFilter(synth_texture, TEXTURE_FILTER_BILINEAR);
    }
#endif

    for (;;) {
        midi_service();
        bool usb_midi_is_mounted = midi_usb_mounted();
        if (usb_midi_is_mounted && !usb_midi_was_mounted) {
            synth_sync_midi(&ssynth);
        }
        usb_midi_was_mounted = usb_midi_is_mounted;

#ifndef EMU
        uint32_t *audio_frames;
        if (audio_i2s_take_buffer(&audio_frames)) {
            synth_render(&ssynth, audio_frames, AUDIO_FRAMES_PER_BUFFER);
            audio_i2s_submit_buffer(audio_frames);
            continue;
        }
#endif
        sensor_service();
        synth_service(&ssynth);
        apply_control(controls_poll());

        sensor_stats_t stats;
        if (sensor_take_window(&stats, synth_sensitivity(&ssynth))) {
            synth_sensor_window(&ssynth, &stats);
        }

        uint8_t active_voices = 0;
        for (unsigned i = 0; i < SYNTH_VOICE_COUNT; ++i) {
            if (ssynth.notes[i].active) ++active_voices;
        }
        uint8_t rhythm_density = 0;
        for (unsigned i = 0; i < 3u; ++i) {
            rhythm_density = (uint8_t)(rhythm_density + ssynth.euclid_pulses[i]);
        }
        uint8_t pending_ratchets = 0;
        for (unsigned i = 0; i < SYNTH_RATCHET_EVENT_COUNT; ++i) {
            if (ssynth.ratchets[i].active) ++pending_ratchets;
        }
        status_rgb_service(synth_program_id(&ssynth),
            ssynth.pitch_bend_enabled != 0u,
            ssynth.raw_mode != 0u,
            ssynth.sensor_expression, ssynth.sensor_proximity,
            active_voices, rhythm_density, pending_ratchets,
            ssynth.note_on_counter,
            ssynth.ratchet_fire_counter,
            ssynth.visual_amp_envelope, ssynth.visual_lfo);

#ifndef EMU
        tight_loop_contents();
#else

        if (WindowShouldClose())
        {
            if (synth_texture.id != 0)
                UnloadTexture(synth_texture);

            amy_stop();
            CloseWindow();
            return 0;
        }

        draw_ui();
#endif
    }

    amy_stop();
}