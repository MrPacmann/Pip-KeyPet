/* Save/restore checks for prototype statistics and settings. */
#include "pip.h"
#include "prototype.h"
#include "voice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "FAIL: %s\n", msg); exit(1); } } while (0)

typedef struct {
    bool initialized;
    int32_t day, birth_day, days[7];
    unsigned steps[7], focus_min[7], focus_sessions[7];
    unsigned steps_total, focus_total, sessions_total;
    int last_steps;
    unsigned games_total, items;
    int32_t event_day;
} stats_t;
typedef struct {
    uint32_t version;
    stats_t stats;
    int work_min, rest_min, screen_s;
    float volume;
    proto_config_t config;
} state_t;

int main(void)
{
    state_t state = {0};
    state.version = 2;
    state.config = (proto_config_t){.name = "Пип", .blink = 1, .intensity = 1, .quiet_from = 22, .quiet_to = 8};
    state.stats.initialized = true;
    state.stats.day = state.stats.birth_day = 20800;
    state.stats.days[0] = 20800;
    state.stats.steps[0] = 1234;
    state.stats.focus_min[0] = 50;
    state.stats.focus_sessions[0] = 2;
    state.stats.steps_total = 98765;
    state.stats.focus_total = 250;
    state.stats.sessions_total = 10;
    state.stats.last_steps = 1234;
    state.work_min = 45;
    state.rest_min = 15;
    state.screen_s = 60;
    state.volume = 0.35f;

    CHECK(proto_state_restore(&state, sizeof state), "valid state accepted");
    voice_init(16000);
    proto_audio_ready();
    CHECK(pip_power_after() == 60, "screen timeout restored");
    CHECK(fabsf(voice_volume() - 0.35f) < 0.001f, "sound volume restored after audio init");
    CHECK(!proto_pomodoro_active(), "interrupted pomodoro not resumed");

    size_t size = 0;
    const state_t *saved = proto_state_save(&size);
    CHECK(size == sizeof state, "stable state size");
    CHECK(saved->stats.steps_total == 98765 && saved->stats.steps[0] == 1234, "steps restored");
    CHECK(saved->stats.focus_total == 250 && saved->stats.sessions_total == 10, "pomodoro totals restored");
    CHECK(saved->work_min == 45 && saved->rest_min == 15, "pomodoro intervals restored");

    state_t invalid = state;
    invalid.version++;
    CHECK(!proto_state_restore(&invalid, sizeof invalid), "unknown version rejected");
    CHECK(!proto_state_restore(&state, sizeof state - 1), "wrong size rejected");
    invalid = state;
    invalid.work_min = 500;
    CHECK(!proto_state_restore(&invalid, sizeof invalid), "invalid interval rejected");
    puts("persistence OK");
    return 0;
}
