#pragma once
#include "lvgl.h"
#include <stdbool.h>
#include <stddef.h>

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
