#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t minimum_us;
    uint32_t maximum_us;
    uint32_t delta_us;
    float mean_us;
    float variance;
    float standard_deviation;
    bool range_fault;
    bool trigger;
} sensor_stats_t;

#define EDGE_QUEUE_SIZE 32u
extern volatile uint32_t edge_queue[EDGE_QUEUE_SIZE];
extern uint8_t interval_count;

void sensor_gpio_irq_emu();
void sensor_init(void);
void sensor_service(void);
bool sensor_take_window(sensor_stats_t *out, float sensitivity);
void sensor_analyze_intervals(
    const uint32_t intervals[10],
    float sensitivity,
    sensor_stats_t *out
);
uint32_t sensor_dropped_edges(void);

#ifdef EMU
uint32_t time_us_32();
#endif
