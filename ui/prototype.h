#pragma once
#include "lvgl.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void proto_init(void);
const void *proto_state_save(size_t *size);
bool proto_state_restore(const void *data, size_t size);
void proto_audio_ready(void);
bool proto_pomodoro_active(void);
void proto_pip_open(lv_obj_t *scr);
void proto_pip_close(void);
void proto_care_open(lv_obj_t *scr);
void proto_pomodoro_open(lv_obj_t *scr);
void proto_pomodoro_close(void);
void proto_settings_open(lv_obj_t *scr);
void proto_catch_open(lv_obj_t *scr);
void proto_catch_close(void);
void proto_dice_open(lv_obj_t *scr);
void proto_dice_close(void);
void proto_dice_imu(float ax, float ay, float az, float dt);

/* Owner-facing customization, shared by the device, panel and persistence. */
typedef struct {
    char name[20];
    uint8_t birthday_day, birthday_month;
    uint8_t clock_face;       /* 0 theme default, 1 dots, 2 dial, 3 big, 4 blocks */
    uint8_t eye_shape, eye_color, blink, intensity;
    uint8_t dnd, quiet, quiet_from, quiet_to;
} proto_config_t;
const proto_config_t *proto_config(void);
void proto_config_set(const proto_config_t *config);
bool proto_sound_allowed(void);
float proto_reaction_scale(void);
int proto_clock_face(void);
uint32_t proto_eye_color(void);
void proto_game_played(void);
void proto_reset(int what); /* 0 statistics, 1 customization, 2 everything */
const char *proto_collection_text(void);
