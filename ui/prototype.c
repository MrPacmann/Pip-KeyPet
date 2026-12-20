#include "prototype.h"
#include "ble_control.h"
#include "pet.h"
#include "pip.h"
#include "shell.h"
#include "theme.h"
#include "voice.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static lv_obj_t *center_text(lv_obj_t *scr, const char *text, int y, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = th_text(scr, font, color, text);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

/* Live activity totals. The ring stores the last seven local days. */
typedef struct {
    bool initialized;
    int32_t day, birth_day, days[7];
    unsigned steps[7], focus_min[7], focus_sessions[7];
    unsigned steps_total, focus_total, sessions_total;
    int last_steps;
} proto_stats_t;
static proto_stats_t stats;

static int32_t today(void) { return (int32_t)(shell_local_time() / 86400); }
static void stats_day(int32_t day)
{
    int slot = day % 7;
    if (stats.days[slot] != day) {
        stats.days[slot] = day;
        stats.steps[slot] = stats.focus_min[slot] = stats.focus_sessions[slot] = 0;
    }
}
static void stats_tick(lv_timer_t *t)
{
    (void)t;
    pip_info_t in;
    pip_get_info(&in);
    int32_t day = today();
    if (day <= 0) return; /* wait until the host has supplied a real wall clock */
    if (!stats.initialized) {
        stats.initialized = true;
        stats.day = stats.birth_day = day;
        stats.last_steps = in.steps;
    }
    if (day != stats.day) { stats.day = day; stats.last_steps = in.steps; }
    stats_day(day);
    int delta = in.steps >= stats.last_steps ? in.steps - stats.last_steps : 0;
    stats.last_steps = in.steps;
    stats.steps[day % 7] += delta;
    stats.steps_total += delta;
}
static void stats_focus(int minutes)
{
    int32_t day = today();
    stats_day(day);
    stats.focus_min[day % 7] += minutes;
    stats.focus_sessions[day % 7]++;
    stats.focus_total += minutes;
    stats.sessions_total++;
}
static void stats_week(unsigned *steps, unsigned *minutes, unsigned *sessions)
{
    *steps = *minutes = *sessions = 0;
    int32_t day = today();
    for (int i = 0; i < 7; i++) if (stats.days[i] <= day && day - stats.days[i] < 7) {
        *steps += stats.steps[i];
        *minutes += stats.focus_min[i];
        *sessions += stats.focus_sessions[i];
    }
}

/* Pip: one scrolling list, refreshed while it is open. */
static lv_obj_t *stat_rows[9];
static lv_timer_t *stat_timer;
static void stats_refresh(lv_timer_t *t)
{
    (void)t;
    if (!stat_rows[0]) return;
    pip_info_t in;
    pip_get_info(&in);
    const char *state = in.asleep ? "Спит" : in.food < .25f ? "Голоден" : in.energy < .25f ? "Хочет спать" :
                        in.fun < .3f ? "Скучает" : in.love < .25f ? "Соскучился" : "Доволен";
    int32_t day = today();
    int slot = day % 7;
    unsigned week_steps, week_minutes, week_sessions;
    stats_week(&week_steps, &week_minutes, &week_sessions);
    lv_label_set_text_fmt(stat_rows[1], "Возраст: %d дн.", stats.initialized ? (int)(day - stats.birth_day + 1) : 1);
    lv_label_set_text_fmt(stat_rows[2], "Состояние: %s", state);
    lv_label_set_text_fmt(stat_rows[3], "Шаги сегодня: %u", stats.steps[slot]);
    lv_label_set_text_fmt(stat_rows[4], "Шаги за неделю: %u", week_steps);
    lv_label_set_text_fmt(stat_rows[5], "Шаги всего: %u", stats.steps_total);
    lv_label_set_text_fmt(stat_rows[6], "Pomodoro сегодня: %u мин / %u", stats.focus_min[slot], stats.focus_sessions[slot]);
    lv_label_set_text_fmt(stat_rows[7], "Pomodoro за неделю: %u мин / %u", week_minutes, week_sessions);
    lv_label_set_text_fmt(stat_rows[8], "Pomodoro всего: %u мин / %u", stats.focus_total, stats.sessions_total);
}
void proto_pip_open(lv_obj_t *scr)
{
    center_text(scr, "Пип", 42, th->body, th->text);
    lv_obj_t *list = lv_obj_create(scr);
    lv_obj_set_size(list, 330, 310);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 91);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 8, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 18, 0);
    for (unsigned i = 0; i < 9; i++) {
        stat_rows[i] = th_text(list, th->small, i == 2 ? th->accent : th->text, i ? "" : "Имя: Пип");
        lv_obj_set_width(stat_rows[i], 300);
        lv_obj_set_style_text_align(stat_rows[i], LV_TEXT_ALIGN_LEFT, 0);
    }
    stats_refresh(NULL);
    stat_timer = lv_timer_create(stats_refresh, 500, NULL);
}
void proto_pip_close(void)
{
    if (stat_timer) lv_timer_delete(stat_timer), stat_timer = NULL;
    memset(stat_rows, 0, sizeof stat_rows);
}

/* Care is deliberately small: feed once, or toggle sleep. */
static void feed_event(lv_event_t *e) { (void)e; pip_action(PIP_ACT_FEED); shell_home(); }
static void sleep_event(lv_event_t *e)
{
    (void)e;
    pet_t *p = pip_pet();
    pet_event(p, p->asleep ? PET_WAKE : PET_SLEEP);
    voice_say(p->asleep ? VOICE_YAWN : VOICE_HAPPY);
    shell_home();
}
void proto_care_open(lv_obj_t *scr)
{
    center_text(scr, "Уход", 62, th->body, th->text);
    th_button_at(scr, 103, 157, 260, "Покормить", true, feed_event);
    pip_info_t in;
    pip_get_info(&in);
    th_button_at(scr, 103, 239, 260, in.asleep ? "Разбудить" : "Уложить спать", false, sleep_event);
}

/* Pomodoro: the state outlives its screen. Each new phase waits for a manual start. */
static struct {
    lv_obj_t *time, *phase, *start_label, *adjust;
    lv_timer_t *ui;
    bool running, work;
    int left, work_min, rest_min;
    uint32_t last;
    unsigned sessions, minutes;
} pm = {.work = true, .work_min = 25, .rest_min = 5, .left = 25 * 60};

/* Only durable data goes here: an interrupted countdown is not resumed after a reboot. */
#define PROTO_STATE_VERSION 1
typedef struct {
    uint32_t version;
    proto_stats_t stats;
    int work_min, rest_min, screen_s;
    float volume;
} proto_persist_t;
static bool restore_volume;
static float restored_volume;

const void *proto_state_save(size_t *size)
{
    static proto_persist_t state;
    state.version = PROTO_STATE_VERSION;
    state.stats = stats;
    state.work_min = pm.work_min;
    state.rest_min = pm.rest_min;
    state.screen_s = pip_power_after();
    state.volume = voice_volume();
    *size = sizeof state;
    return &state;
}
bool proto_state_restore(const void *data, size_t size)
{
    if (!data || size != sizeof(proto_persist_t)) return false;
    proto_persist_t state;
    memcpy(&state, data, sizeof state); /* the NVS byte buffer need not be aligned */
    bool screen_ok = state.screen_s == 15 || state.screen_s == 30 || state.screen_s == 60;
    if (state.version != PROTO_STATE_VERSION || state.work_min < 5 || state.work_min > 90 ||
        state.rest_min < 5 || state.rest_min > 30 || !screen_ok || !isfinite(state.volume) ||
        state.volume < 0 || state.volume > 1) return false;
    stats = state.stats;
    pm.running = false;
    pm.work = true;
    pm.work_min = state.work_min;
    pm.rest_min = state.rest_min;
    pm.left = pm.work_min * 60;
    pip_power(state.screen_s);
    restored_volume = state.volume;
    restore_volume = true;
    return true;
}
void proto_audio_ready(void)
{
    if (!restore_volume) return;
    /* voice_init() resets the mixer, so the saved level is applied afterwards. */
    restore_volume = false;
    voice_set_volume(restored_volume);
}

static void pm_text(void)
{
    if (!pm.time) return;
    lv_label_set_text_fmt(pm.time, "%02d:%02d", pm.left / 60, pm.left % 60);
    lv_label_set_text(pm.phase, th_label(pm.work ? "Работа" : "Отдых"));
    lv_label_set_text(pm.start_label, th_label(pm.running ? "Пауза" : "Начать"));
    lv_label_set_text_fmt(pm.adjust, "%d мин", pm.work ? pm.work_min : pm.rest_min);
}
static void pm_tick(lv_timer_t *t)
{
    (void)t;
    uint32_t now = lv_tick_get();
    if (pm.running) {
        int elapsed = (int)((now - pm.last) / 1000);
        if (elapsed > 0) {
            pm.last += elapsed * 1000;
            pm.left -= elapsed;
            if (pm.left <= 0) {
                if (pm.work) { pm.sessions++; pm.minutes += pm.work_min; stats_focus(pm.work_min); }
                pm.running = false;
                pm.work = !pm.work;
                pm.left = (pm.work ? pm.work_min : pm.rest_min) * 60;
                voice_say(VOICE_ALARM); /* one short prompt, not a continuous alarm */
                pip_react(PIP_HAPPY, 2, "pomodoro");
            }
        }
    } else pm.last = now;
    pm_text();
}
static void pm_start(lv_event_t *e)
{
    (void)e;
    pm.running = !pm.running;
    pm.last = lv_tick_get();
    pm_text();
}
static void pm_reset(lv_event_t *e)
{
    (void)e;
    pm.running = false;
    pm.work = true;
    pm.left = pm.work_min * 60;
    pm_text();
}
static void pm_change(lv_event_t *e)
{
    if (pm.running) return;
    int direction = (int)(intptr_t)lv_event_get_user_data(e);
    int *minutes = pm.work ? &pm.work_min : &pm.rest_min;
    int lo = 5, hi = pm.work ? 90 : 30;
    *minutes += direction * 5;
    if (*minutes < lo) *minutes = lo;
    if (*minutes > hi) *minutes = hi;
    pm.left = *minutes * 60;
    pm_text();
}
void proto_pomodoro_open(lv_obj_t *scr)
{
    pm.phase = center_text(scr, pm.work ? "Работа" : "Отдых", 35, th->body, th->accent);
    lv_obj_t *minus = th_button_at(scr, 101, 82, 56, "−", false, pm_change);
    lv_obj_remove_event_cb(minus, pm_change);
    lv_obj_add_event_cb(minus, pm_change, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    pm.adjust = center_text(scr, "25 мин", 98, th->small, th->dim);
    lv_obj_t *plus = th_button_at(scr, 309, 82, 56, "+", false, pm_change);
    lv_obj_remove_event_cb(plus, pm_change);
    lv_obj_add_event_cb(plus, pm_change, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    pm.time = center_text(scr, "25:00", 137, th->digits, th->text);
    lv_obj_t *start = th_button_at(scr, 103, 280, 260, "Начать", true, pm_start);
    pm.start_label = lv_obj_get_child(start, 0);
    th_button_at(scr, 133, 350, 200, "Сбросить", false, pm_reset);
    pm_text();
}
void proto_pomodoro_close(void) { pm.time = NULL; pm.phase = NULL; pm.start_label = NULL; pm.adjust = NULL; }

static void sound_event(lv_event_t *e)
{
    lv_obj_t *b = lv_event_get_target(e);
    voice_set_volume(voice_volume() > 0 ? 0 : .8f);
    lv_label_set_text(lv_obj_get_child(b, 0), th_label(voice_volume() > 0 ? "Звук: вкл." : "Звук: выкл."));
}
static void sleep_timeout_event(lv_event_t *e)
{
    lv_obj_t *b = lv_event_get_target(e);
    int next = pip_power_after() == 15 ? 30 : pip_power_after() == 30 ? 60 : 15;
    pip_power(next);
    lv_label_set_text_fmt(lv_obj_get_child(b, 0), "Экран: %d с", next);
}
static void bluetooth_event(lv_event_t *e)
{
    lv_obj_t *b = lv_event_get_target(e);
    ble_set_enabled(!ble_is_enabled());
    lv_label_set_text(lv_obj_get_child(b, 0), th_label(ble_is_enabled() ? "Bluetooth: вкл." : "Bluetooth: выкл."));
}
void proto_settings_open(lv_obj_t *scr)
{
    center_text(scr, "Настройки", 48, th->body, th->text);
    lv_obj_t *snd = th_button_at(scr, 83, 116, 300, "", false, sound_event);
    lv_label_set_text(lv_obj_get_child(snd, 0), th_label(voice_volume() > 0 ? "Звук: вкл." : "Звук: выкл."));
    lv_obj_t *sleep = th_button_at(scr, 83, 188, 300, "", false, sleep_timeout_event);
    lv_label_set_text_fmt(lv_obj_get_child(sleep, 0), "Экран: %d с", pip_power_after());
    lv_obj_t *bt = th_button_at(scr, 83, 260, 300, "", false, bluetooth_event);
    lv_label_set_text(lv_obj_get_child(bt, 0), th_label(ble_is_enabled() ? "Bluetooth: вкл." : "Bluetooth: выкл."));
    center_text(scr, "Без связи выключится через 5 мин", 351, th->small, th->dim);
}

/* Catch Pip: a small reaction game, deliberately limited to 30 seconds. */
static struct {
    lv_obj_t *target, *score, *time;
    lv_timer_t *timer;
    int hits, left;
    uint32_t last;
} cg;
static void catch_place(void)
{
    lv_obj_set_pos(cg.target, 70 + lv_rand(0, 240), 116 + lv_rand(0, 190));
}
static void catch_hit(lv_event_t *e)
{
    (void)e;
    cg.hits++;
    lv_label_set_text_fmt(cg.score, "Поймано: %d", cg.hits);
    voice_say(VOICE_HAPPY);
    catch_place();
}
static void catch_tick(lv_timer_t *t)
{
    (void)t;
    uint32_t now = lv_tick_get();
    if (now - cg.last < 1000) return;
    cg.last += 1000;
    if (--cg.left >= 0) lv_label_set_text_fmt(cg.time, "%d с", cg.left);
    if (cg.left <= 0) {
        lv_timer_delete(cg.timer), cg.timer = NULL;
        lv_obj_add_flag(cg.target, LV_OBJ_FLAG_HIDDEN);
        pip_action(PIP_ACT_PLAY);
        lv_label_set_text(cg.time, th_label("Готово!"));
    }
}
void proto_catch_open(lv_obj_t *scr)
{
    memset(&cg, 0, sizeof cg);
    cg.left = 30;
    cg.score = center_text(scr, "Поймано: 0", 46, th->body, th->text);
    cg.time = center_text(scr, "30 с", 82, th->small, th->accent);
    cg.target = lv_button_create(scr);
    lv_obj_set_size(cg.target, 82, 82);
    lv_obj_set_style_radius(cg.target, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(cg.target, lv_color_hex(th->accent), 0);
    lv_obj_set_style_shadow_width(cg.target, 0, 0);
    lv_obj_add_event_cb(cg.target, catch_hit, LV_EVENT_CLICKED, NULL);
    lv_obj_t *eyes = th_text(cg.target, th->body, th->bg, "•  •");
    lv_obj_center(eyes);
    catch_place();
    cg.last = lv_tick_get();
    cg.timer = lv_timer_create(catch_tick, 100, NULL);
}
void proto_catch_close(void)
{
    if (cg.timer) lv_timer_delete(cg.timer), cg.timer = NULL;
}

/* Two dice: tap either die or shake the keychain. The short roll settles on two independent faces. */
static struct {
    lv_obj_t *die[2], *sum;
    lv_timer_t *timer;
    int value[2], rolls;
    float rest;
} dd;

static void dice_face(int n)
{
    static const uint8_t dots[7][9] = {
        {0},
        {0, 0, 0, 0, 1, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0, 0, 0, 1},
        {1, 0, 0, 0, 1, 0, 0, 0, 1},
        {1, 0, 1, 0, 0, 0, 1, 0, 1},
        {1, 0, 1, 0, 1, 0, 1, 0, 1},
        {1, 0, 1, 1, 0, 1, 1, 0, 1},
    };
    lv_obj_clean(dd.die[n]);
    for (int i = 0; i < 9; i++) if (dots[dd.value[n]][i]) {
        lv_obj_t *p = th_box(dd.die[n], 18 + i % 3 * 32, 18 + i / 3 * 32, 16, 16, LV_RADIUS_CIRCLE, th->bg);
        lv_obj_remove_flag(p, LV_OBJ_FLAG_CLICKABLE);
    }
}
static void dice_tick(lv_timer_t *t)
{
    (void)t;
    for (int n = 0; n < 2; n++) { dd.value[n] = lv_rand(1, 6); dice_face(n); }
    if (--dd.rolls <= 0 && dd.timer) { lv_timer_delete(dd.timer); dd.timer = NULL; }
    lv_label_set_text_fmt(dd.sum, "%d + %d = %d", dd.value[0], dd.value[1], dd.value[0] + dd.value[1]);
}
static void dice_tap(lv_event_t *e)
{
    (void)e;
    dd.rolls = 12;
    if (!dd.timer) dd.timer = lv_timer_create(dice_tick, 70, NULL);
    voice_say(VOICE_TICK);
}
void proto_dice_open(lv_obj_t *scr)
{
    memset(&dd, 0, sizeof dd);
    center_text(scr, "Два кубика", 60, th->body, th->text);
    for (int n = 0; n < 2; n++) {
        dd.die[n] = lv_button_create(scr);
        lv_obj_set_size(dd.die[n], 116, 116);
        lv_obj_set_pos(dd.die[n], 102 + n * 146, 178);
        lv_obj_set_style_radius(dd.die[n], 24, 0);
        lv_obj_set_style_bg_color(dd.die[n], lv_color_hex(th->text), 0);
        lv_obj_set_style_shadow_width(dd.die[n], 0, 0);
        lv_obj_add_event_cb(dd.die[n], dice_tap, LV_EVENT_CLICKED, NULL);
        dd.value[n] = n + 1;
        dice_face(n);
    }
    dd.sum = center_text(scr, "", 338, th->body, th->accent);
    lv_label_set_text_fmt(dd.sum, "%d + %d = %d", dd.value[0], dd.value[1], dd.value[0] + dd.value[1]);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, dice_tap, LV_EVENT_CLICKED, NULL);
}
void proto_dice_close(void) { if (dd.timer) lv_timer_delete(dd.timer), dd.timer = NULL; }
void proto_dice_imu(float ax, float ay, float az, float dt)
{
    dd.rest -= dt;
    float jolt = fabsf(sqrtf(ax * ax + ay * ay + az * az) - 1);
    if (dd.rest <= 0 && jolt > .7f) { dd.rest = 1; dice_tap(NULL); }
}

bool proto_pomodoro_active(void) { return pm.running || !pm.work || pm.left != pm.work_min * 60; }
void proto_init(void)
{
    lv_timer_create(pm_tick, 250, NULL);
    lv_timer_create(stats_tick, 500, NULL);
}
