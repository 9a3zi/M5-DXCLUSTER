#include <stdio.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "nvs_flash.h"
#include "driver/ppa.h"
#include "bsp_tab5.h"
#include "wifi_net.h"
#include "audio.h"
#include "dx.h"
#include "watch.h"
#include "net_cfg.h"
#include "station_settings.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs.h"
#include <stdlib.h>
#include <ctype.h>
#include "nunito_bitmap.h"
#define PW 1280
#define PH 720
#define W 640
#define H 360
#define RGB(r,g,b) ((uint16_t)((((r)&248)<<8)|(((g)&252)<<3)|((b)>>3)))
#define BG RGB(13,22,30)
#define FG RGB(220,232,240)
#define BLUE RGB(30,100,145)
#define GOLD RGB(255,195,70)
#define GREEN RGB(80,220,150)
#define MUTED RGB(120,145,160)
static uint16_t *fb; static ppa_client_handle_t ppa; static int index_fb;
static void rect(int x,int y,int w,int h,uint16_t c){
    int x0=x*2,y0=y*2,x1=(x+w)*2,y1=(y+h)*2;
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>PW)x1=PW;
    if(y1>PH)y1=PH;
    for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++)fb[j*PW+i]=c;
}
static inline void blend(int x,int y,uint16_t c,unsigned a){
    if(!a || (unsigned)x>=PW || (unsigned)y>=PH)return;
    uint16_t *d=&fb[y*PW+x];
    if(a==15){*d=c;return;}
    unsigned b=15-a,v=*d;
    unsigned r=(((c>>11)*a+(v>>11)*b+7)/15);
    unsigned g=((((c>>5)&63)*a+((v>>5)&63)*b+7)/15);
    unsigned bl=(((c&31)*a+(v&31)*b+7)/15);
    *d=(uint16_t)((r<<11)|(g<<5)|bl);
}
static void glyph(int x,int y,int scale,uint16_t c,unsigned ch){
    if(ch<32||ch>126)ch='?';
    const uint8_t *g=nunito_alpha[ch-32];
    for(int j=0;j<34;j++)for(int i=0;i<20;i++){
        unsigned v=g[j*10+i/2],a=(i&1)?v&15:v>>4;
        if(a)for(int dy=0;dy<scale;dy++)for(int dx=0;dx<scale;dx++)blend(x+i*scale+dx,y+j*scale+dy,c,a);
    }
}
static void text(int x,int y,uint16_t c,const char *s){
    for(;*s&&x+10<=W;s++,x+=10)glyph(x*2,y*2,1,c,(unsigned char)*s);
}
static void button(int x,int y,int w,const char *s,bool on){rect(x,y,w-2,22,on?BLUE:RGB(37,49,60));text(x+3,y+2,FG,s);}
static void present(void){esp_err_t e=ppa_do_scale_rotate_mirror(ppa,&(ppa_srm_oper_config_t){.in={.buffer=fb,.pic_w=PW,.pic_h=PH,.block_w=PW,.block_h=PH,.srm_cm=PPA_SRM_COLOR_MODE_RGB565},.out={.buffer=bsp_tab5_display_get_frame_buffer(index_fb),.buffer_size=720*1280*2,.pic_w=720,.pic_h=1280,.srm_cm=PPA_SRM_COLOR_MODE_RGB565},.rotation_angle=PPA_SRM_ROTATION_ANGLE_90,.scale_x=1,.scale_y=1});if(e==ESP_OK){bsp_tab5_display_flush(index_fb);index_fb^=1;}}
/* Startup animation, adapted from the M5-SDR splash for the 640x360 buffer. */
static void splash_text(int x,int y,int scale,uint16_t color,const char *s)
{
    for (; *s; ++s, x += 10 * scale)
        glyph(x*2,y*2,scale,color,(unsigned char)*s);
}
static void startup_splash(const char *saved_call)
{
    const char title[] = "M5-CLUSTER";
    const char *call = saved_call && saved_call[0] ? saved_call : "9A3ZI";
    const int ts = 5;
    int cs = 4;
    while (cs > 1 && strlen(call) * 10 * cs > W - 80) --cs;
    const int tx = (W - (int)strlen(title) * 10 * ts) / 2;
    const int cx = (W - (int)strlen(call) * 10 * cs) / 2;
    for (int frame = 0; frame < 25; ++frame) {
        rect(0,0,W,H,RGB(5,10,25));
        for (int y = 0; y < H; y += 8) {
            int d = y > H/2 ? y-H/2 : H/2-y;
            int glow = 10 + (H/2-d)/12;
            rect(0,y,W,1,RGB(5,glow,30+glow));
        }
        uint16_t edge = RGB(23,95,124);
        rect(20,20,46,2,edge); rect(20,20,2,18,edge);
        rect(W-66,20,46,2,edge); rect(W-22,20,2,18,edge);
        rect(20,H-22,46,2,edge); rect(20,H-38,2,18,edge);
        rect(W-66,H-22,46,2,edge); rect(W-22,H-38,2,18,edge);
        int sweep = (W-100)*(frame+1)/25;
        rect(50,65,W-100,2,RGB(25,44,67));
        rect(50,65,sweep,2,RGB(0,180,185));
        rect(50+sweep-4,61,4,10,RGB(130,245,235));
        char reveal[sizeof title] = {0};
        size_t visible = (size_t)(frame+1);
        if (visible > strlen(title)) visible = strlen(title);
        memcpy(reveal,title,visible);
        splash_text(tx+3,103,ts,RGB(9,47,61),reveal);
        splash_text(tx,100,ts,RGB(85,238,219),reveal);
        if (frame >= 6) {
            int level = (frame-5)*24;
            if (level > 255) level = 255;
            splash_text(cx+2,207,cs,RGB(40,35,13),call);
            splash_text(cx,205,cs,RGB(level,195*level/255,72*level/255),call);
        }
        rect(75,H-48,W-150,5,RGB(27,43,61));
        rect(75,H-48,(W-150)*(frame+1)/25,5,RGB(0,187,152));
        present();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
static const char keys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*/,";
static const char netkeys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
static const char symbols[]="!@#$%^&*()-_=+[]{};:'\"\\|,.<>/?`~ ";
/* Same idle delay choices as M5-SDR; zero disables display sleep. */
static const uint32_t scr_seconds[] = {0,30,60,120,300,600};
static const char *const scr_labels[] = {"OFF","30 S","1 MIN","2 MIN","5 MIN","10 MIN"};
#define SCR_COUNT ((int)(sizeof scr_seconds / sizeof scr_seconds[0]))
static int screen_delay_load(void)
{
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open("ui", NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_u8(h,"scroff",&v) != ESP_OK) v = 0;
        nvs_close(h);
    }
    return v < SCR_COUNT ? v : 0;
}
static bool screen_delay_save(int v)
{
    nvs_handle_t h;
    if (nvs_open("ui", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_u8(h,"scroff",(uint8_t)v);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e == ESP_OK;
}
static int brightness_load(void)
{
    nvs_handle_t h;
    uint8_t v = 100;
    if (nvs_open("ui", NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_u8(h, "brightness", &v) != ESP_OK) v = 100;
        nvs_close(h);
    }
    return v >= 5 && v <= 100 ? v : 100;
}
static bool brightness_save(int v)
{
    nvs_handle_t h;
    if (nvs_open("ui", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_u8(h, "brightness", (uint8_t)v);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e == ESP_OK;
}
static bool reset_settings(void){
 const char *names[]={"station","dxwatch","dxsound","ui"};
 for(int i=0;i<4;i++){nvs_handle_t h;if(nvs_open(names[i],NVS_READWRITE,&h)!=ESP_OK)return false;esp_err_t e=nvs_erase_all(h);if(e==ESP_OK)e=nvs_commit(h);nvs_close(h);if(e!=ESP_OK)return false;}return true;
}
static bool valid_grid(char *g){size_t n=strlen(g);if(n!=4&&n!=6&&n!=8)return false;for(size_t i=0;i<n;i++)g[i]=toupper((unsigned char)g[i]);return g[0]>='A'&&g[0]<='R'&&g[1]>='A'&&g[1]<='R'&&isdigit((unsigned char)g[2])&&isdigit((unsigned char)g[3])&&(n<6||(g[4]>='A'&&g[4]<='X'&&g[5]>='A'&&g[5]<='X'))&&(n<8||(isdigit((unsigned char)g[6])&&isdigit((unsigned char)g[7])));}
/* Tab5 battery monitor. Positive current = discharge. */
#define BAT_SHUNT_OHM 0.005f
static i2c_master_dev_handle_t bat_dev;
static bool bat_valid, bat_charge, bat_charge_known=true;
static float bat_v, bat_a;
static int bat_pct;
static int64_t bat_next;
static esp_err_t bat_read(uint8_t reg, uint16_t *value)
{
    uint8_t b[2];
    esp_err_t e=i2c_master_transmit_receive(bat_dev,&reg,1,b,2,30);
    if(e==ESP_OK)*value=((uint16_t)b[0]<<8)|b[1];
    return e;
}
static void bat_init(void)
{
    i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x41,.scl_speed_hz=100000};
    if(i2c_master_bus_add_device(bsp_tab5_get_i2c_bus(),&cfg,&bat_dev)!=ESP_OK){bat_dev=NULL;return;}
    uint16_t id;
    if(bat_read(0xfe,&id)!=ESP_OK||id!=0x5449){i2c_master_bus_rm_device(bat_dev);bat_dev=NULL;return;}
    /* 16 averages, 1.1 ms conversions, continuous shunt and bus. */
    uint8_t config[]={0,0x45,0x27};
    if(i2c_master_transmit(bat_dev,config,sizeof config,30)!=ESP_OK){i2c_master_bus_rm_device(bat_dev);bat_dev=NULL;}
}
static int bat_estimate(float v)
{
    static const float volts[]={6.0f,6.6f,7.0f,7.2f,7.4f,7.6f,7.8f,8.0f,8.23f};
    static const int pct[]={0,5,10,20,40,60,80,90,100};
    if(v<=volts[0])return 0;
    for(int i=1;i<9;i++)if(v<=volts[i])return pct[i-1]+(int)((v-volts[i-1])*(pct[i]-pct[i-1])/(volts[i]-volts[i-1]));
    return 100;
}
static void bat_poll(int64_t now)
{
    if(now<bat_next)return;
    bat_next=now+2000000;
    uint16_t v, sh;
    bat_valid=bat_dev&&bat_read(2,&v)==ESP_OK&&bat_read(1,&sh)==ESP_OK;
    if(bat_valid){bat_v=v*0.00125f;bat_a=(int16_t)sh*0.0000025f/BAT_SHUNT_OHM;bat_valid=bat_v>=6.0f&&bat_v<=8.5f;bat_pct=bat_estimate(bat_v);}
    if(!bat_valid&&(bat_charge||!bat_charge_known)){
        bat_charge_known=bsp_tab5_set_battery_charge(false)==ESP_OK;
        if(bat_charge_known)bat_charge=false;
    }
}

static void ui(void *arg){(void)arg;unsigned band=0,mode=0;int skip=0;bool watch=false,alarm=true,prev=false;static spot_t rows[9];int menu=0,field=0,page=0,exp_offset=0; bool showpass=false; station_settings_t cfg; station_settings_get(&cfg); char msg[64]=""; bool setup=false,sound=false,wp=true,we=true;int vol=35,dur=5;size_t cursor=0;char edit[256]="";startup_splash(cfg.callsign);
int screen_delay = screen_delay_load();
int brightness = brightness_load();
int saved_brightness = brightness;
bool brightness_drag = false;
bool screen_off = false;
int64_t last_touch = esp_timer_get_time();
for(;;){esp_lcd_touch_point_data_t p[2];int n=bsp_tab5_touch_read(p,2);
int64_t tick = esp_timer_get_time();
bat_poll(tick);
if (n > 0) last_touch = tick;
if (n > 0 && !prev) audio_touch_beep();
if (screen_off) {
    if (n > 0) {
        bsp_tab5_display_set_brightness(brightness);
        screen_off = false;
        prev = true; /* consume wake touch until release */
    }
    vTaskDelay(pdMS_TO_TICKS(50));
    continue;
}
if (n <= 0 && screen_delay && tick-last_touch >= (int64_t)scr_seconds[screen_delay]*1000000) {
    bsp_tab5_display_set_brightness(0);
    screen_off = true;
    prev = false;
    vTaskDelay(pdMS_TO_TICKS(50));
    continue;
}
if(menu==7){
    if(n>0){
        int bx=(1280-p[0].y)/2, by=p[0].x/2;
        if(!prev && by>=95 && by<145 && bx>=20 && bx<=620) brightness_drag=true;
        if(brightness_drag){
            if(bx<20)bx=20;
            if(bx>620)bx=620;
            int v=5+(bx-20)*95/600;
            if(v!=brightness){brightness=v;bsp_tab5_display_set_brightness(v);}
        }
    }else if(brightness_drag){
        brightness_drag=false;
        if(brightness!=saved_brightness){
            if(brightness_save(brightness)){saved_brightness=brightness;msg[0]=0;}
            else snprintf(msg,sizeof msg,"Brightness save failed");
        }
    }
}
if(n>0&&!prev){int x=(1280-p[0].y)/2,y=p[0].x/2;if(x>=0&&x<W){if(menu==1){
if(y>=45&&y<67){menu=2;field=0;page=0;msg[0]=0;station_settings_get(&cfg);}
else if(y>=80&&y<102){menu=3;field=2;page=0;msg[0]=0;station_settings_get(&cfg);}
else if(y>=115&&y<137){menu=0;watch_get(edit,sizeof edit,&wp,&we);cursor=strlen(edit);setup=true;}
else if(y>=150&&y<172){menu=0;audio_alarm_get(&vol,&dur);sound=true;}
else if(y>=185&&y<207){menu=x<320?4:8;msg[0]=0;}
else if(y>=220&&y<242){menu=5;exp_offset=0;}
else if(y>=255&&y<277){menu=6;msg[0]=0;}
else if(y>=290&&y<312){if(x<320)menu=0;else{int next=(screen_delay+1)%SCR_COUNT;if(screen_delay_save(next)){screen_delay=next;msg[0]=0;}else snprintf(msg,sizeof msg,"Screen setting save failed");}}
else if(y>=325&&y<347){if(x<320){menu=7;msg[0]=0;}else audio_alarm_stop();}
}else if(menu==7){if(y>=280&&y<302){if(brightness==saved_brightness||brightness_save(brightness)){saved_brightness=brightness;menu=1;msg[0]=0;}else snprintf(msg,sizeof msg,"Brightness save failed");}}
else if(menu==8){if(y>=245&&y<267){bool enable=bat_charge_known&&!bat_charge;if(!enable||bat_valid){esp_err_t e=bsp_tab5_set_battery_charge(enable);bat_charge_known=e==ESP_OK;if(e==ESP_OK){bat_charge=enable;msg[0]=0;}else snprintf(msg,sizeof msg,"Charger control failed");}}else if(y>=310&&y<332)menu=1;}
else if(menu==4){if(y>=310&&y<332)menu=1;}
else if(menu==5){if(y>=310&&y<332){if(x<160){exp_offset=exp_offset>=24?exp_offset-24:0;}else if(x<320){char a[1][20];int total;time_t t;watch_snapshot(0,a,1,&total,&t);if(exp_offset+24<total)exp_offset+=24;}else if(x<480)watch_refresh();else menu=1;}}
else if(menu==6){if(y>=250&&y<272){if(x<320){audio_alarm_stop();if(reset_settings())esp_restart();else snprintf(msg,sizeof msg,"Reset failed; retry");}else menu=1;}}
else if(menu==2||menu==3){
char *v[]={cfg.ssid,cfg.password,cfg.callsign,cfg.host,cfg.port,cfg.grid};
size_t cap[]={sizeof cfg.ssid,sizeof cfg.password,sizeof cfg.callsign,sizeof cfg.host,sizeof cfg.port,sizeof cfg.grid};
if(y>=28&&y<50){field=menu==2?0:2;}
else if(y>=52&&y<74){field=menu==2?1:3;}
else if(y>=76&&y<98&&menu==3){field=4;}
else if(y>=100&&y<118&&menu==3){field=5;}
else if(y>=120&&y<260){int k=((y-120)/20)*10+x/64;const char *ks=page?symbols:netkeys;size_t len=strlen(v[field]);if(k<(int)strlen(ks)&&len+1<cap[field]){v[field][len]=ks[k];v[field][len+1]=0;}}
else if(y>=264&&y<286){size_t len=strlen(v[field]);if(x<160){if(len)v[field][len-1]=0;}else if(x<320)v[field][0]=0;else if(x<480)page=!page;else showpass=!showpass;}
else if(y>=292&&y<314){if(x>=480){menu=1;}else if(x<320){bool ok=cfg.ssid[0]&&cfg.callsign[0]&&cfg.host[0]&&cfg.port[0];for(char *q=cfg.port;*q;q++)if(!isdigit((unsigned char)*q))ok=false;long port=strtol(cfg.port,NULL,10);if(port<1||port>65535)ok=false;for(char *q=cfg.callsign;*q;q++){if(!isalnum((unsigned char)*q)&&*q!='/')ok=false;*q=toupper((unsigned char)*q);}for(char *q=cfg.host;*q;q++)if(isspace((unsigned char)*q))ok=false;if(ok&&valid_grid(cfg.grid)&&station_settings_save(&cfg)){audio_alarm_stop();esp_restart();}else snprintf(msg,sizeof msg,"Invalid settings or save failed");}}
}else if(sound){
if(y>=65&&y<87){vol=x*100/639;audio_alarm_config(vol,dur,false);}
else if(y>=125&&y<147){dur=1+x*59/639;audio_alarm_config(vol,dur,false);}
else if(y>=190&&y<212){if(x<320){audio_alarm_stop();audio_alarm_start();}else audio_alarm_stop();}
else if(y>=280&&y<302){audio_alarm_stop();audio_alarm_config(vol,dur,true);sound=false;}
}else if(setup){
if(y<25&&x>=480){audio_alarm_stop();}
else if(y>=60&&y<82){if(x<200)wp=!wp;else if(x<400)we=!we;}
else if(y>=100&&y<120){size_t len=strlen(edit);size_t off=cursor>55?cursor-55:0;size_t pos=off+(size_t)(x/10);cursor=pos<len?pos:len;}
else if(y>=120&&y<270){int k=((y-120)/30)*10+x/64;size_t len=strlen(edit);if(k<(int)strlen(keys)&&len<sizeof edit-1){memmove(edit+cursor+1,edit+cursor,len-cursor+1);edit[cursor++]=keys[k];}}
else if(y>=280&&y<302){size_t len=strlen(edit);if(x<160&&cursor){memmove(edit+cursor-1,edit+cursor,len-cursor+1);cursor--;}else if(x>=160&&x<320){edit[0]=0;cursor=0;}else if(x>=320&&x<480){watch_save(edit,wp,we);setup=false;}else if(x>=480)setup=false;}
else if(y>=308&&y<330){if(x<160&&cursor)cursor--;else if(x>=160&&x<320&&cursor<strlen(edit))cursor++;else if(x>=320){audio_alarm_get(&vol,&dur);sound=true;}}
}else if(y<25&&x>=300&&x<420){watch=!watch;skip=0;}else if(y<25&&x>=420&&x<500){menu=1;}else if(y>=28&&y<50){int i=x/91;if(i>6)i=6;band=i?band^(1u<<i):0;skip=0;}else if(y>=52&&y<74){int i=7+x/91;if(i>13)i=13;band^=1u<<i;skip=0;}else if(y>=76&&y<98){int i=x/91;if(i>6)i=6;mode=i?mode^(1u<<i):0;skip=0;}else if(y>=318&&y<340){if(x<140){watch=!watch;skip=0;}else if(x<280){if(audio_alarm_active())audio_alarm_stop();else{alarm=!alarm;dx_alarm(alarm);}}else if(x<400){skip=skip>=9?skip-9:0;}else if(x<520){if(dx_snapshot(rows,1,band,mode,skip+9,watch)>0)skip+=9;}else skip=0;}}}prev=n>0;
rect(0,0,W,H,BG);if(menu){
if(menu==1){text(5,3,GREEN,"SETUP");button(0,45,640,"WIFI SETUP",false);button(0,80,640,"CLUSTER SETUP",false);button(0,115,640,"ALERT SETUP",false);button(0,150,640,"ALARM SOUND",false);button(0,185,320,"DEVICE INFO",false);button(320,185,320,"BATTERY / POWER",false);button(0,220,640,"DX EXPEDITION LIST",false);button(0,255,640,"FACTORY RESET",false);button(0,290,320,"BACK",true);char scr[40];snprintf(scr,sizeof scr,"SCREEN OFF: %s",scr_labels[screen_delay]);button(320,290,320,scr,screen_delay!=0);if(msg[0])text(5,5,GOLD,msg);button(0,325,320,"DISPLAY BRIGHTNESS",false);button(320,325,320,"STOP ALARM",audio_alarm_active());}
else if(menu==8){char b[80];text(5,3,GREEN,"BATTERY / POWER");
if(bat_valid){snprintf(b,sizeof b,"Estimated level: %d%%",bat_pct);text(20,40,bat_pct<20?RGB(255,80,80):GREEN,b);rect(20,65,400,20,MUTED);rect(20,65,4*bat_pct,20,GREEN);
snprintf(b,sizeof b,"Voltage: %.3f V",bat_v);text(20,100,FG,b);snprintf(b,sizeof b,"Current: %+.0f mA",bat_a*1000);text(20,125,FG,b);snprintf(b,sizeof b,"Power: %+.2f W",bat_v*bat_a);text(20,150,FG,b);text(20,175,FG,bat_a< -0.02f?"CHARGING":bat_a>0.02f?"DISCHARGING":"IDLE / NO NET CURRENT");if(bat_a>0.05f){snprintf(b,sizeof b,"Approx. remaining: %.1f h",2.0f*bat_pct/100.0f/bat_a);text(20,200,MUTED,b);}}
else text(20,50,GOLD,"Battery reading unavailable / out of range");
button(0,245,640,!bat_charge_known?"CHARGER UNKNOWN - TURN OFF":bat_charge?"CHARGER ON - TURN OFF":"CHARGER OFF - TURN ON",bat_charge&&bat_charge_known);text(5,280,GOLD,msg);button(0,310,640,"BACK",true);}
else if(menu==7){char b[64];text(5,3,GREEN,"DISPLAY SETTINGS");snprintf(b,sizeof b,"BRIGHTNESS: %d%%",brightness);text(20,55,FG,b);rect(20,105,600,26,MUTED);rect(20,105,(brightness-5)*600/95,26,BLUE);int knob=20+(brightness-5)*600/95;rect(knob-4,100,8,36,FG);text(20,150,MUTED,"5%");text(580,150,MUTED,"100%");text(20,200,GOLD,msg);button(0,280,640,"SAVE & BACK",true);}
else if(menu==4){char b[100];text(5,3,GREEN,"DEVICE INFO - V0.5");snprintf(b,sizeof b,"IP: %s",wifi_net_ip());text(5,40,FG,b);wifi_ap_record_t ap;if(wifi_net_connected()&&esp_wifi_sta_get_ap_info(&ap)==ESP_OK)snprintf(b,sizeof b,"WiFi RSSI: %d dBm",(int)ap.rssi);else snprintf(b,sizeof b,"WiFi RSSI: unavailable");text(5,65,FG,b);unsigned long sec=(unsigned long)(esp_timer_get_time()/1000000);snprintf(b,sizeof b,"Uptime: %lu h %lu min %lu sec",sec/3600,(sec/60)%60,sec%60);text(5,90,FG,b);snprintf(b,sizeof b,"Call: %s  Grid: %s",cfg.callsign,cfg.grid);text(5,115,FG,b);watch_status(b,sizeof b);text(5,140,FG,b);char a[1][20];int total;time_t t;watch_snapshot(0,a,1,&total,&t);if(t){struct tm tm;gmtime_r(&t,&tm);strftime(b,sizeof b,"NG3K updated: %Y-%m-%d %H:%M UTC",&tm);}else snprintf(b,sizeof b,"NG3K: no successful update yet");text(5,165,FG,b);button(0,310,640,"BACK",true);}
else if(menu==5){char a[24][20],b[80];int total;time_t t;int n=watch_snapshot(exp_offset,a,24,&total,&t);if(exp_offset>=total&&exp_offset){exp_offset=0;n=watch_snapshot(0,a,24,&total,&t);}text(5,3,GREEN,"DX EXPEDITION LIST - NG3K");watch_status(b,sizeof b);text(5,27,MUTED,b);snprintf(b,sizeof b,"Showing %d-%d of %d",n?exp_offset+1:0,exp_offset+n,total);text(5,50,FG,b);for(int i=0;i<n;i++)text(5+(i/12)*320,76+(i%12)*18,FG,a[i]);button(0,310,160,"PREV",false);button(160,310,160,"NEXT",false);button(320,310,160,"UPDATE NOW",true);button(480,310,160,"BACK",false);}
else if(menu==6){text(5,3,GOLD,"FACTORY RESET");text(5,70,FG,"Erase WiFi, cluster, alarm and screen settings?");text(5,100,FG,"Device will restart with net_cfg.h defaults.");text(5,150,GOLD,msg);button(0,250,320,"CONFIRM RESET",false);button(320,250,320,"CANCEL",true);}
else {text(5,3,GREEN,menu==2?"WIFI SETUP":"CLUSTER SETUP");const char *names[]={"SSID","PASSWORD","CALLSIGN","HOST","PORT","GRID"};const char *v[]={cfg.ssid,cfg.password,cfg.callsign,cfg.host,cfg.port,cfg.grid};int first=menu==2?0:2,last=menu==2?2:6;for(int i=first;i<last;i++){char b[65];const char *val=v[i];size_t len=strlen(val);if(i==1&&!showpass){snprintf(b,sizeof b,"%s: %.*s",names[i],(int)(len>48?48:len),"************************************************");}else snprintf(b,sizeof b,"%s: %.49s",names[i],val+(len>49?len-49:0));button(0,28+(i-first)*24,640,b,field==i);}const char *ks=page?symbols:netkeys;for(int k=0;k<(int)strlen(ks);k++){char a[2]={ks[k],0};button((k%10)*64,120+(k/10)*20,64,a,false);}button(0,264,160,"BACKSPACE",false);button(160,264,160,"CLEAR",false);button(320,264,160,page?"ABC/123":"SYMBOLS",false);button(480,264,160,showpass?"HIDE PASS":"SHOW PASS",false);button(0,292,320,"SAVE & CONNECT",true);button(480,292,160,"CANCEL",false);text(5,322,GOLD,msg);}
present();vTaskDelay(pdMS_TO_TICKS(120));continue;}if(sound){char b[64];text(5,3,GREEN,"ALARM SOUND SETUP");snprintf(b,sizeof b,"VOLUME: %d%%",vol);text(5,40,FG,b);rect(0,65,640,22,MUTED);rect(0,65,vol*640/100,22,BLUE);snprintf(b,sizeof b,"DURATION: %d sec",dur);text(5,100,FG,b);rect(0,125,640,22,MUTED);rect(0,125,(dur-1)*640/59,22,BLUE);button(0,190,320,"TEST ALARM",false);button(320,190,320,"STOP ALARM",audio_alarm_active());button(0,280,640,"SAVE & BACK",true);present();vTaskDelay(pdMS_TO_TICKS(120));continue;}if(setup){text(5,3,GREEN,"ALERT SETUP - comma separated");button(480,0,160,"STOP ALARM",audio_alarm_active());button(0,60,200,"PREFIX WATCH",wp);button(200,60,200,"DX EXPEDITIONS",we);char st[48];watch_status(st,sizeof st);text(5,35,MUTED,st);size_t off=cursor>55?cursor-55:0; text(0,100,FG,edit+off);rect((cursor-off)*10,117,9,2,GOLD);for(int k=0;k<(int)strlen(keys);k++){char a[2]={keys[k],0};button((k%10)*64,120+(k/10)*30,64,a,false);}button(0,280,160,"BACKSPACE",false);button(160,280,160,"CLEAR",false);button(320,280,160,"SAVE",true);button(480,280,160,"CANCEL",false);button(0,308,160,"< CURSOR",false);button(160,308,160,"CURSOR >",false);button(320,308,320,"ALARM SOUND",false);present();vTaskDelay(pdMS_TO_TICKS(120));continue;}char heading[48];snprintf(heading,sizeof heading,"M5-DXCLUSTER  %.15s",cfg.callsign);text(5,3,GREEN,heading);char line[100],status[48];unsigned count,alerts;dx_status(status,sizeof status,&count,&alerts);time_t now=time(NULL);struct tm tm;gmtime_r(&now,&tm);if(wifi_net_time_ok())strftime(line,sizeof line,"%H:%M UTC",&tm);else strcpy(line,"--:-- UTC");line[5]=0;text(585,3,MUTED,line);char battery_label[9];if(bat_valid)snprintf(battery_label,sizeof battery_label,"%s%d%%",bat_a< -0.02f?"+":"",bat_pct);else strcpy(battery_label,"BAT?");text(505,3,bat_valid?(bat_pct<20?RGB(255,80,80):GREEN):MUTED,battery_label);button(300,0,120,watch?"ALERT ONLY":"ALL SPOTS",watch);button(420,0,80,"SETUP",false);
for(int i=0;i<14;i++){button((i%7)*91,28+(i/7)*24,91,bands[i],i==0?band==0:(band&(1u<<i))!=0);}
for(int i=0;i<7;i++){button(i*91,76,91,modes[i],i==0?mode==0:(mode&(1u<<i))!=0);}
text(5,101,MUTED,"UTC");text(65,101,MUTED,"DX CALL");text(155,101,MUTED,"kHz");text(255,101,MUTED,"MODE");text(315,101,MUTED,"SPOTTER");text(405,101,MUTED,"COMMENT");int nr=dx_snapshot(rows,9,band,mode,skip,watch);for(int i=0;i<nr;i++){spot_t *s=&rows[i];int y=121+i*21;rect(0,y,W,20,i%2?RGB(22,33,43):RGB(17,27,36));uint16_t c=s->exp?RGB(80,190,255):s->watch?GOLD:FG;snprintf(line,sizeof line,"%.5s",s->utc);text(5,y+1,c,line);snprintf(line,sizeof line,"%.8s",s->call);text(65,y+1,c,line);snprintf(line,sizeof line,"%.1f",s->khz);text(155,y+1,c,line);text(255,y+1,c,modes[s->mode]);snprintf(line,sizeof line,"%.8s",s->spotter);text(315,y+1,c,line);text(405,y+1,c,s->comment);}if(!nr)text(10,150,MUTED,"Waiting for matching DX spots...");button(0,318,140,watch?"ALERT ONLY":"ALL SPOTS",watch);button(140,318,140,audio_alarm_active()?"STOP ALARM":alarm?"ALARM ON":"ALARM OFF",alarm);button(280,318,120,"PREV",false);button(400,318,120,"NEXT",false);button(520,318,120,"LIVE",skip==0);snprintf(line,sizeof line,"%.27s | Spots:%u Alerts:%u",status,count,alerts);text(4,342,wifi_net_connected()?GREEN:MUTED,line);present();vTaskDelay(pdMS_TO_TICKS(120));}}
void app_main(void){ESP_ERROR_CHECK(bsp_tab5_init(&(bsp_tab5_config_t){.display.fb_num=2,.touch.interrupt=true,.wifi.enable=false,.bluetooth.enable=false}));ESP_ERROR_CHECK(nvs_flash_init());bsp_tab5_display_set_brightness(brightness_load());audio_init();bat_init();fb=heap_caps_aligned_alloc(64,PW*PH*2,MALLOC_CAP_SPIRAM);configASSERT(fb);ESP_ERROR_CHECK(ppa_register_client(&(ppa_client_config_t){.oper_type=PPA_OPERATION_SRM},&ppa));watch_init();dx_start();configASSERT(xTaskCreate(ui,"dx_ui",8192,NULL,3,NULL)==pdPASS);wifi_net_init();}
