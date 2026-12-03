#include "audio.h"
#include "bsp_tab5.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "esp_log.h"
#include <string.h>
static esp_codec_dev_handle_t codec;
static SemaphoreHandle_t mu;
static int volume=35, duration=5;
static int64_t start, end, beep_end;
static bool ready;
void audio_alarm_get(int *v,int *d){xSemaphoreTake(mu,portMAX_DELAY);*v=volume;*d=duration;xSemaphoreGive(mu);}
void audio_alarm_config(int v,int d,bool save){
    if(v<0)v=0;
    if(v>100)v=100;
    if(d<1)d=1;
    if(d>60)d=60;
    xSemaphoreTake(mu,portMAX_DELAY);volume=v;duration=d;xSemaphoreGive(mu);
    if(save){nvs_handle_t h;if(nvs_open("dxsound",NVS_READWRITE,&h)==ESP_OK){nvs_set_u8(h,"vol",v);nvs_set_u8(h,"dur",d);nvs_commit(h);nvs_close(h);}}
}
void audio_alarm_start(void){xSemaphoreTake(mu,portMAX_DELAY);int64_t now=esp_timer_get_time();if(ready&&now>=end){start=now;end=now+(int64_t)duration*1000000;}xSemaphoreGive(mu);}
void audio_alarm_stop(void){xSemaphoreTake(mu,portMAX_DELAY);end=0;xSemaphoreGive(mu);}
bool audio_alarm_active(void){xSemaphoreTake(mu,portMAX_DELAY);bool a=esp_timer_get_time()<end;xSemaphoreGive(mu);return a;}
void audio_touch_beep(void) {
    xSemaphoreTake(mu, portMAX_DELAY);
    int64_t now = esp_timer_get_time();
    if (ready && now >= end) beep_end = now + 40000;
    xSemaphoreGive(mu);
}
static void output(void *arg)
{
    (void)arg;
    static int16_t buf[960];
    uint32_t phase = 0;
    int oldvol = -1;
    for (;;) {
        xSemaphoreTake(mu, portMAX_DELAY);
        int64_t now = esp_timer_get_time();
        bool active = now < end;
        bool tone = active && ((now - start) % 600000 < 300000);
        bool beep = !active && now < beep_end;
        if (active) beep_end = 0;
        int v = volume;
        xSemaphoreGive(mu);

        if (v != oldvol) {
            esp_codec_dev_set_out_vol(codec, v);
            oldvol = v;
        }
        if ((tone || beep) && v) {
            for (int i = 0; i < 480; i++) {
                int16_t amplitude = beep ? 3000 : 10000;
                int16_t sample = (phase & 0x80000000u) ? amplitude : -amplitude;
                phase += beep ? 214748365u : 161061274u;
                buf[2*i] = sample;
                buf[2*i+1] = sample;
            }
        } else {
            memset(buf, 0, sizeof buf);
            phase = 0;
        }
        // Keep feeding silence while idle so DMA cannot replay old tones.
        if (esp_codec_dev_write(codec, buf, sizeof buf) != 0) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}
void audio_init(void){mu=xSemaphoreCreateMutex();configASSERT(mu);nvs_handle_t h;uint8_t v;if(nvs_open("dxsound",NVS_READONLY,&h)==ESP_OK){if(nvs_get_u8(h,"vol",&v)==ESP_OK&&v<=100)volume=v;if(nvs_get_u8(h,"dur",&v)==ESP_OK&&v>=1&&v<=60)duration=v;nvs_close(h);}codec=bsp_tab5_audio_speaker_init();if(!codec)return;esp_codec_dev_sample_info_t fs={.bits_per_sample=16,.channel=2,.sample_rate=48000};if(esp_codec_dev_open(codec,&fs)!=0)return;ready=xTaskCreatePinnedToCore(output,"alarm_audio",4096,NULL,5,NULL,1)==pdPASS;}
