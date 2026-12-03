#pragma once
#include <stdbool.h>
void audio_init(void);
void audio_alarm_get(int *v,int *d);
void audio_alarm_config(int v,int d,bool save);
void audio_alarm_start(void);
void audio_alarm_stop(void);
bool audio_alarm_active(void);

void audio_touch_beep(void);
