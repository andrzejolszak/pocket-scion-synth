#include "synth.h"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "midi_uart.h"

#ifndef EMU
#include "pico/multicore.h"
#include "pico/platform.h"
#endif

#include "raw_capture.h"

#include <faust/dsp/dsp.h>
#include "faust_osc.h"

// PRA32-U uses Arduino's boolean alias in its otherwise portable DSP headers.
using boolean = bool;
uint8_t g_midi_ch = 0;
#define PRA32_U_USE_2_CORES_FOR_SIGNAL_PROCESSING
#include "pra32-u-constants.h"
// #include "pra32-u-synth.h"

static FAUSTFLOAT faust_outputL[256];
static FAUSTFLOAT faust_outputR[256];

namespace {

// Full PRA32-U engine. The hot render path and lookup tables remain in SRAM;
// chorus and stereo/ping-pong delay are enabled again after timing validation.
// PRA32_U_Synth<false> engine;

ScionFaustOsc faust_osc;

constexpr float sensitivity_values[] = {
    2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.5f, 8.0f
};

constexpr int32_t volume_gain_q15[] = {
    0, 16384, 26216, 32768, 45876, 58984,
    72088, 111412, 114688, 117964, 124520, 131072
};

constexpr float duration_multipliers[] = {
    0.25f, 0.40f, 0.65f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f
};

constexpr int8_t scales[][7] = {
    {0, 2, 3, 7, 10, 12, 14},
    {0, 2, 4, 7, 9, 12, 16},
    {0, 1, 5, 7, 8, 12, 13},
    {0, 3, 5, 6, 10, 12, 15},
    {0, 2, 4, 7, 9, 11, 14},
    {0, 2, 4, 6, 8, 10, 12},
    {0, 2, 3, 5, 7, 8, 11},
    {0, 2, 4, 6, 7, 9, 11},
    {0, 1, 2, 3, 6, 7, 10},
    {0, 1, 3, 4, 6, 7, 9},
    {0, 2, 4, 5, 7, 9, 11},
    {0, 3, 5, 7, 10, 12, 15},
    {0, 2, 5, 7, 9, 12, 14},
    {0, 1, 3, 6, 7, 10, 12},
    {0, 2, 4, 7, 9, 11, 12},
    {0, 1, 2, 5, 6, 9, 11},
};

// Each scene has a distinct tempo and melodic contour. Three sensor-controlled
// Euclidean lanes create bass, melody and upper-voice rhythms.
constexpr uint8_t scene_bpm[] = {
    92, 106, 84, 118, 72, 124, 78, 68, 132, 148, 104, 96, 88, 120, 82, 156
};
constexpr uint8_t bank_tempo_percent[] = {100, 100, 90, 125, 108, 70, 112, 135};
constexpr uint8_t euclid_lengths[][3] = {
    {16, 12,  7},
    {16, 15,  9},
    {16, 14, 11},
    {16, 11, 13},
    {16, 13,  8},
    {16,  9,  7},
    {16, 15, 11},
    {16, 13, 15},
    {16,  7,  5},
    {16, 11,  9},
    {16, 13, 10},
    {16, 12, 16},
    {16, 15,  8},
    {16,  8,  6},
    {16, 14,  9},
    {16,  7, 13},
};
constexpr uint8_t melodic_motifs[][16] = {
    {0, 2, 1, 4, 0, 3, 2, 5, 1, 4, 3, 6, 2, 5, 1, 3},
    {0, 1, 3, 2, 4, 2, 5, 3, 1, 3, 6, 4, 2, 5, 3, 1},
    {0, 3, 1, 2, 0, 4, 2, 1, 3, 5, 2, 4, 1, 3, 6, 2},
    {0, 2, 4, 1, 3, 5, 2, 6, 1, 4, 2, 5, 3, 6, 4, 2},
    {0, 4, 2, 5, 1, 3, 6, 2, 4, 1, 5, 3, 2, 6, 1, 4},
    {0, 3, 6, 2, 5, 1, 4, 0, 2, 5, 1, 6, 3, 0, 4, 2},
    {0, 2, 1, 5, 3, 2, 6, 4, 1, 3, 0, 5, 2, 4, 6, 1},
    {0, 4, 1, 6, 2, 5, 3, 1, 5, 2, 6, 3, 4, 0, 2, 5},
    {0, 1, 4, 2, 5, 3, 6, 1, 3, 5, 2, 4, 6, 0, 5, 2},
    {0, 6, 2, 5, 1, 4, 3, 6, 2, 0, 5, 3, 1, 6, 4, 2},
    {0, 2, 4, 3, 1, 5, 2, 6, 3, 1, 4, 2, 5, 0, 3, 1},
    {0, 3, 0, 4, 1, 5, 2, 6, 0, 4, 2, 5, 1, 6, 3, 0},
    {0, 5, 2, 6, 3, 1, 4, 2, 5, 0, 3, 6, 1, 4, 2, 5},
    {0, 1, 6, 2, 5, 3, 4, 0, 6, 1, 5, 2, 4, 3, 6, 1},
    {0, 2, 3, 5, 1, 4, 6, 2, 0, 5, 3, 1, 6, 4, 2, 3},
    {0, 6, 1, 5, 2, 4, 3, 0, 5, 1, 6, 2, 4, 0, 3, 6},
};

struct scene_t {
    uint8_t osc1_wave, osc1_shape, osc1_morph, sub_mix;
    uint8_t osc2_wave, osc2_coarse, osc2_pitch, osc_mix;
    uint8_t cutoff, resonance, filter_eg, filter_key_track;
    uint8_t eg_attack, eg_decay, eg_sustain, eg_release;
    uint8_t eg_osc_amt, eg_osc_dst, voice_mode, portamento;
    uint8_t lfo_wave, lfo_rate, lfo_depth, lfo_fade;
    uint8_t lfo_osc_amt, lfo_osc_dst, lfo_filter_amt, amp_gain;
    uint8_t amp_attack, amp_decay, amp_sustain, amp_release;
    uint8_t filter_mode, eg_amp_mod, release_equals_decay, pitch_bend_range;
    uint8_t breath_filter_amt, breath_amp_mod, eg_velocity, amp_velocity;
    uint8_t voice_assignment;
    uint8_t chorus_mix, chorus_rate, chorus_depth;
    uint8_t delay_feedback, delay_time, delay_mode;
};

constexpr uint8_t scene_count = 16u;
constexpr uint8_t bank_count = 8u;
static_assert(sizeof(bank_tempo_percent) / sizeof(bank_tempo_percent[0]) ==
              bank_count, "Every bank needs a tempo profile");
static_assert(sizeof(scales) / sizeof(scales[0]) == scene_count);
static_assert(sizeof(scene_bpm) / sizeof(scene_bpm[0]) == scene_count);
static_assert(sizeof(euclid_lengths) / sizeof(euclid_lengths[0]) == scene_count);
static_assert(sizeof(melodic_motifs) / sizeof(melodic_motifs[0]) == scene_count);

uint32_t random_u32(synth_t *synth) {
    uint32_t x = synth->random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    synth->random_state = x;
    return x;
}

float clampf(float value, float low, float high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

uint8_t clamp_u7(int value) {
    if (value < 0) return 0;
    if (value > 127) return 127;
    return static_cast<uint8_t>(value);
}

struct sensor_route_t {
    uint8_t breath_max;
    uint8_t modulation_max;
    float cutoff_range;
    float resonance_range;
    float morph_range;
    float lfo_rate_range;
    float bend_scale;
    int8_t density_offset;
    float ratchet_scale;
};

sensor_route_t sensor_route(uint8_t bank, uint8_t program) {
    static constexpr sensor_route_t routes[8] = {
        {  0,   0, 34.0f, 14.0f, 70.0f, 48.0f, 0.55f,  0, 0.85f}, // Legacy
        {127, 127, 34.0f, 14.0f, 42.0f, 24.0f, 1.00f,  0, 1.00f}, // Foundation
        {127,  76, 24.0f, 10.0f, 58.0f, 18.0f, 0.65f, -1, 0.72f}, // Organic
        { 54,  62, 42.0f, 20.0f, 28.0f, 32.0f, 0.35f,  2, 1.45f}, // Percussive
        { 86,  70, 38.0f, 24.0f, 34.0f, 22.0f, 0.85f,  1, 1.12f}, // Bass/Lead
        {108,  54, 18.0f,  8.0f, 46.0f, 12.0f, 0.45f, -2, 0.45f}, // Atmosphere
        { 92, 112, 46.0f, 22.0f, 72.0f, 40.0f, 1.10f,  0, 1.08f}, // Spectral
        {127, 127, 56.0f, 30.0f, 92.0f, 56.0f, 1.40f,  2, 1.75f}, // Extreme
    };
    sensor_route_t result = routes[bank];
    if (program == 14u) result.breath_max = 127u;
    if (program == 10u) result.bend_scale *= 1.25f;
    if (program == 13u) result.ratchet_scale *= 1.20f;
    return result;
}

int16_t scale_sample(int16_t sample, int32_t gain_q15) {
    // Halve the Q15 gain first and compensate in the post-shift. This safely
    // supports 4x gain with a fast 32-bit multiply in the 48 kHz render loop.
    int32_t scaled = (static_cast<int32_t>(sample) * (gain_q15 >> 1)) >> 14;
    if (scaled > 32767) scaled = 32767;
    if (scaled < -32768) scaled = -32768;
    return static_cast<int16_t>(scaled);
}

#ifndef EMU
void __not_in_flash_func(core1_entry)
#else
void core1_entry
#endif
    () {
    for (;;) {
        // if (!engine.secondary_core_process()) {
        //     tight_loop_contents();
        // }

        // TODO:
        //if (audio_buffer_ready()) {
        //    process_midi_queue();
        //    update_faust_parameters();
        //
        //    faust_dsp->compute(
        //        BLOCK_SIZE,
        //        nullptr,
        //        outputs
        //    );
        //
        //    submit_audio_buffer();
        //}

#ifndef EMU
        tight_loop_contents();
#endif
    }
}

int allocate_note_slot(synth_t *synth) {
    for (unsigned i = 0; i < SYNTH_VOICE_COUNT; ++i) {
        if (!synth->notes[i].active) return static_cast<int>(i);
    }
    return -1;
}

uint8_t midi_channel_for_lane(const synth_t *synth, unsigned lane) {
    return synth->midi_multichannel ? static_cast<uint8_t>(lane % 3u) : 0u;
}

template <typename Function>
void for_each_midi_channel(const synth_t *synth, Function function) {
    unsigned count = synth->midi_multichannel ? 3u : 1u;
    for (unsigned channel = 0; channel < count; ++channel) {
        function(static_cast<uint8_t>(channel));
    }
}

}  // namespace

extern "C" {

void synth_init(synth_t *synth) {
    std::memset(synth, 0, sizeof(*synth));
    synth->random_state = 0x51c10a7du;
    synth->rhythm_seed = 0x6d2b79f5u;
    synth->root_note = 45;
    synth->program_index = 0;
    synth->bank_index = 0;
    synth->pitch_bend_enabled = 0;
    synth->sensitivity_index = 4;
    synth->volume_index = 7;
    synth->duration_index = 3;
    synth->master_gain_q15 = volume_gain_q15[synth->volume_index];
//    engine.initialize();
    // TODO:
    // multicore_launch_core1(core1_entry);
    faust_osc.init(SYNTH_SAMPLE_RATE);

    printf("sizeof(FAUSTFLOAT) = %zu\n", sizeof(FAUSTFLOAT));
}

void synth_set_sensitivity_step(synth_t *synth, int direction) {
    int index = static_cast<int>(synth->sensitivity_index) + direction;
    constexpr int maximum = 7;
    if (index < 0) index = 0;
    if (index > maximum) index = maximum;
    synth->sensitivity_index = static_cast<uint8_t>(index);
    if (synth->raw_mode) return;
    for_each_midi_channel(synth, [index](uint8_t channel) {
        midi_control_change(channel, 20,
                            static_cast<uint8_t>(index * 127 / 7));
    });
}

void synth_set_volume_step(synth_t *synth, int direction) {
    int index = static_cast<int>(synth->volume_index) + direction;
    constexpr int maximum = 11;
    if (index < 0) index = 0;
    if (index > maximum) index = maximum;
    synth->volume_index = static_cast<uint8_t>(index);
    synth->master_gain_q15 = volume_gain_q15[index];
    if (synth->raw_mode) return;
    for_each_midi_channel(synth, [index](uint8_t channel) {
        midi_control_change(channel, 7,
                            static_cast<uint8_t>(index * 127 / 11));
    });
}

void synth_set_duration_step(synth_t *synth, int direction) {
    int index = static_cast<int>(synth->duration_index) + direction;
    constexpr int maximum = 7;
    if (index < 0) index = 0;
    if (index > maximum) index = maximum;
    synth->duration_index = static_cast<uint8_t>(index);
    if (synth->raw_mode) return;
    for_each_midi_channel(synth, [index](uint8_t channel) {
        midi_control_change(channel, 21,
                            static_cast<uint8_t>(index * 127 / 7));
    });
}

void synth_set_root_step(synth_t *synth, int direction) {
    int note = static_cast<int>(synth->root_note) + direction;
    if (note < 24) note = 24;
    if (note > 72) note = 72;
    synth->root_note = static_cast<uint8_t>(note);
    if (synth->raw_mode) return;
    for_each_midi_channel(synth, [synth](uint8_t channel) {
        midi_control_change(channel, 22, synth->root_note);
    });
}

uint8_t synth_program_id(const synth_t *synth) {
    return static_cast<uint8_t>(synth->bank_index * scene_count +
                                synth->program_index);
}

void synth_sync_midi(const synth_t *synth) {
    if (synth->raw_mode) return;
    uint8_t id = synth_program_id(synth);
    for_each_midi_channel(synth, [synth, id](uint8_t channel) {
        midi_control_change(channel, 0, synth->bank_index);
        midi_control_change(channel, 32, 0);
        midi_program_change(channel, synth->program_index);
        midi_control_change(channel, 23, id);
        midi_control_change(channel, 24,
                            synth->midi_multichannel ? 127u : 0u);
        midi_control_change(channel, 20,
            static_cast<uint8_t>(synth->sensitivity_index * 127u / 7u));
        midi_control_change(channel, 7,
            static_cast<uint8_t>(synth->volume_index * 127u / 11u));
        midi_control_change(channel, 21,
            static_cast<uint8_t>(synth->duration_index * 127u / 7u));
        midi_control_change(channel, 22, synth->root_note);
        midi_pitch_bend(channel, 8192u);
    });
}

void synth_next_mode(synth_t *synth) {

}

void synth_next_bank(synth_t *synth) {

}

void synth_toggle_pitch_bend(synth_t *synth) {
    synth->pitch_bend_enabled ^= 1u;
    if (!synth->pitch_bend_enabled) {
//        engine.pitch_bend(0, 64);
        if (!synth->raw_mode) for_each_midi_channel(synth, [](uint8_t channel) {
            midi_pitch_bend(channel, 8192u);
        });
    }
}

void synth_toggle_midi_mode(synth_t *synth) {
//    engine.control_change(ALL_NOTES_OFF, 0);
    if (!synth->raw_mode) for_each_midi_channel(synth, [](uint8_t channel) {
        midi_control_change(channel, 123, 0);
    });
    for (unsigned i = 0; i < SYNTH_VOICE_COUNT; ++i) {
        synth_note_t &note = synth->notes[i];
        if (note.active || note.midi_note_off_pending) {
            if (!synth->raw_mode) midi_note_off(note.midi_channel, note.note);
        }
        note.active = 0u;
        note.midi_note_off_pending = 0u;
    }
    for (unsigned i = 0; i < SYNTH_RATCHET_EVENT_COUNT; ++i) {
        synth->ratchets[i].active = 0u;
    }
    synth->next_ratchet_frame = 0u;
    synth->midi_multichannel ^= 1u;
    synth_sync_midi(synth);
}

void synth_toggle_raw_mode(synth_t *synth) {
    bool enabling = synth->raw_mode == 0u;
    if (enabling) midi_discard_pending();
//    engine.control_change(ALL_NOTES_OFF, 0);
    for (unsigned i = 0; i < SYNTH_VOICE_COUNT; ++i) {
        synth_note_t &note = synth->notes[i];
        if (enabling && (note.active || note.midi_note_off_pending)) {
            midi_note_off(note.midi_channel, note.note);
        }
        note.active = 0u;
        note.midi_note_off_pending = 0u;
    }
    for (unsigned i = 0; i < SYNTH_RATCHET_EVENT_COUNT; ++i) {
        synth->ratchets[i].active = 0u;
    }
    synth->next_ratchet_frame = 0u;
    if (enabling) {
        for_each_midi_channel(synth, [](uint8_t channel) {
            midi_control_change(channel, 123, 0);
        });
    }
    synth->raw_mode = enabling ? 1u : 0u;
    synth->raw_previous_status = 0u;
    synth->raw_unchanged_frames = 0u;
    synth->next_step_frame = synth->transport_frame;
    if (!enabling) synth_sync_midi(synth);
}

float synth_sensitivity(const synth_t *synth) {
    return sensitivity_values[synth->sensitivity_index];
}

void synth_sensor_window(synth_t *synth, const sensor_stats_t *stats) {
    if (stats->range_fault) return;

    ++synth->sensor_window_counter;
    float raw_expression = stats->standard_deviation / std::fmax(stats->mean_us, 1.0f);
    raw_expression = clampf(raw_expression * 8.0f, 0.0f, 1.0f);
    synth->sensor_expression += (raw_expression - synth->sensor_expression) * 0.16f;
    float raw_proximity = 1.0f - clampf(stats->mean_us / 100000.0f, 0.0f, 1.0f);
    synth->sensor_proximity += (raw_proximity - synth->sensor_proximity) * 0.12f;
    if (synth->raw_mode) return;

    const uint8_t mode = synth_program_id(synth);
    const uint8_t patch = mode % scene_count;
    const uint8_t bank = mode / scene_count;
    const bool pitch_bend_enabled = synth->pitch_bend_enabled != 0u;
    const sensor_route_t route = sensor_route(bank, patch);
}

uint16_t sine_approx(uint32_t counter)
{
    int32_t x = (int32_t)(counter & 0x3FF);

    if (x > 512)
        x -= 1024;

    int32_t ax = (x < 0) ? -x : x;

    int32_t y = (int32_t)((4LL * x * (512 - ax) * 1000) / 262144);

    return (uint16_t)(y + 1000);
}

static inline uint16_t float_to_uint16(float x)
{
    if (x < -1.0f) x = -1.0f;
    if (x > 1.0f) x = 1.0f;

    return (uint16_t)((x + 1.0f) * 32767.5f);
}

#ifndef EMU
void __not_in_flash_func(synth_render)
#else
void synth_render
#endif
    (synth_t *synth, uint32_t *stereo_frames, uint32_t frame_count) {
    if (synth->raw_mode) {
        bool captured = raw_capture_copy_latest(stereo_frames, frame_count);
        for (uint32_t frame = 0; frame < frame_count; ++frame) {
            uint32_t status = stereo_frames[frame];
            if (captured && status != synth->raw_previous_status) {
                synth->raw_unchanged_frames = 0u;
            } else if (captured) {
                ++synth->raw_unchanged_frames;
            }
            synth->raw_previous_status = status;

            // GPIO0_STATUS bit 17 is INFROMPAD. This is the exact field read
            // by the original 20 kHz DMA capture and renderer at 0x10002810.
            int16_t raw = captured && synth->raw_unchanged_frames <= 1200u
                ? ((status & 0x00020000u) ? -8000 : 8000)
                : 0;
            int16_t sample = scale_sample(raw, synth->master_gain_q15);
            stereo_frames[frame] =
                (static_cast<uint32_t>(static_cast<uint16_t>(sample * 16)) << 16) |
                static_cast<uint16_t>(sample * 16);
        }
        synth->transport_frame += frame_count;
        return;
    }

    synth->frame++;
    uint16_t random = static_cast<uint16_t>(random_u32(synth));

    FAUSTFLOAT* outputs[2] = { faust_outputL, faust_outputR };
    faust_osc.compute(static_cast<int>(frame_count), NULL, outputs);

    float* out = (float*)stereo_frames;
    int16_t left = 0;
    for (uint32_t frame = 0; frame < frame_count; ++frame) {
        FAUSTFLOAT sampleL = faust_outputL[frame];
        FAUSTFLOAT sampleR = faust_outputR[frame];

        stereo_frames[frame] = (static_cast<uint32_t>(static_cast<uint16_t>(scale_sample(float_to_uint16(sampleL), synth->master_gain_q15))) << 16) |
            static_cast<uint16_t>(scale_sample(float_to_uint16(sampleR), synth->master_gain_q15));

        // uint16_t modd = sine_approx(frame);
        // int16_t sample = scale_sample(random, synth->master_gain_q15);
        // stereo_frames[frame] = (static_cast<uint32_t>(static_cast<uint16_t>(sample)) << 16) |
        //          static_cast<uint16_t>(sample );
    }
}

void synth_service(synth_t *synth) {
    if (synth->raw_mode) return;
    for (unsigned i = 0; i < SYNTH_VOICE_COUNT; ++i) {
        synth_note_t &note = synth->notes[i];
        if (!note.midi_note_off_pending) continue;
        midi_note_off(note.midi_channel, note.note);
        note.midi_note_off_pending = 0;
    }
}

}  // extern "C"
