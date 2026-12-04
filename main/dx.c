#include "dx.h"
#include "net_cfg.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>
#include <math.h>
const char *const bands[]={"ALL","160m","80m","60m","40m","30m","20m","17m","15m","12m","10m","6m","2m","70cm"};
const char *const modes[]={"ALL","CW","SSB","FT8","FT4","RTTY","OTHER"};
static const double limits[][2]={{0,0},{1800,2000},{3500,4000},{5250,5450},{7000,7300},{10100,10150},{14000,14350},{18068,18168},{21000,21450},{24890,24990},{28000,29700},{50000,54000},{144000,148000},{430000,440000}};
/* Approximate Region 1 HF band plan; mixed/digital segments stay OTHER. */
static int infer_mode(double f, int band){
 static const double cw_end[]={0,1838,3570,0,7040,10130,14070,18095,21070,24915,28070};
 static const double ssb_start[]={0,1843,3600,0,7060,0,14112,18111,21151,24931,28300};
 static const double ft8[]={1840,3573,5357,7074,10136,14074,18100,21074,24915,28074,50313,50323,144174};
 static const double ft4[]={3575,7047.5,10140,14080,18104,21140,24919,28180,50318,144170};
 for(size_t i=0;i<sizeof ft8/sizeof *ft8;i++)if(f>=ft8[i]&&f<ft8[i]+3)return 3;
 for(size_t i=0;i<sizeof ft4/sizeof *ft4;i++)if(f>=ft4[i]&&f<ft4[i]+3)return 4;
 if(band>0&&band<=10){if(cw_end[band]&&f<cw_end[band])return 1;if(ssb_start[band]&&f>=ssb_start[band]&&(band!=10||f<29200))return 2;}
 if(band==11&&f>=50100&&f<50130)return 1;
 if(band==11&&f>=50130&&f<50300)return 2;
 if(band==12&&f>=144025&&f<144100)return 1;
 if(band==12&&f>=144150&&f<144400)return 2;
 return 6;
}
bool dx_parse(const char *line, spot_t *s){
 memset(s,0,sizeof *s); int n=0; if(sscanf(line,"DX de %19[^:]: %lf %19s %n",s->spotter,&s->khz,s->call,&n)!=3 || !n || !isfinite(s->khz) || s->khz<=0) return false;
 for(int i=1;i<14;i++) if(s->khz>=limits[i][0]&&s->khz<=limits[i][1]) s->band=i;
 snprintf(s->comment,sizeof s->comment,"%.95s",line+n); char *p=s->comment; size_t len=strlen(p); while(len&&isspace((unsigned char)p[len-1]))p[--len]=0;
 for(size_t i=0;i+4<len;i++) if(isdigit((unsigned char)p[i])&&isdigit((unsigned char)p[i+1])&&isdigit((unsigned char)p[i+2])&&isdigit((unsigned char)p[i+3])&&p[i+4]=='Z'&&(i==0||isspace((unsigned char)p[i-1]))){snprintf(s->utc,sizeof s->utc,"%.4sZ",p+i);p[i]=0;break;}
 char upper[96]; snprintf(upper,sizeof upper,"%s",p); for(char *q=upper;*q;q++)*q=toupper((unsigned char)*q);
 s->mode=6; if(strstr(upper,"FT8"))s->mode=3;else if(strstr(upper,"FT4"))s->mode=4;else if(strstr(upper,"RTTY"))s->mode=5;else if(strstr(upper,"CW"))s->mode=1;else if(strstr(upper,"SSB")||strstr(upper,"USB")||strstr(upper,"LSB"))s->mode=2;else if(strstr(upper,"FM")||strstr(upper,"AM ")||strstr(upper,"PSK")||strstr(upper,"DIGI")||strstr(upper,"JS8"))s->mode=6;else s->mode=infer_mode(s->khz,s->band);
 char list[]=DX_WATCH; char *save=NULL; for(char *t=strtok_r(list,",",&save);t;t=strtok_r(NULL,",",&save)){size_t k=strlen(t);if(k&&((t[k-1]=='*'&&!strncasecmp(t,s->call,k-1))||!strcasecmp(t,s->call)))s->watch=true;}
 return true;
}
#ifndef DX_HOST_TEST
#include "wifi_net.h"
#include "station_settings.h"
#include "watch.h"
#include "audio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_timer.h"
#include <errno.h>
static spot_t ring[200]; static int head,used; static unsigned total,alerts; static bool alarm_on=true; static SemaphoreHandle_t lock; static char status[48]="Starting";
static struct {char call[20];int band;int64_t time;} recent[64]; static unsigned ri;
static void state(const char *s){xSemaphoreTake(lock,portMAX_DELAY);snprintf(status,sizeof status,"%s",s);xSemaphoreGive(lock);}
void dx_alarm(bool enabled){xSemaphoreTake(lock,portMAX_DELAY);alarm_on=enabled;if(!enabled)audio_alarm_stop();xSemaphoreGive(lock);}
void dx_status(char *out,int size,unsigned *count,unsigned *a){xSemaphoreTake(lock,portMAX_DELAY);snprintf(out,size,"%s",status);*count=total;*a=alerts;xSemaphoreGive(lock);}
int dx_snapshot(spot_t *out,int max,unsigned band,unsigned mode,int skip,bool watch){int n=0;xSemaphoreTake(lock,portMAX_DELAY);for(int i=0;i<used&&n<max;i++){spot_t *s=&ring[(head+199-i)%200];if((band&&!(band&(1u<<s->band)))||(mode&&!(mode&(1u<<s->mode)))||(watch&&!s->watch))continue;if(skip>0){skip--;continue;}out[n++]=*s;}xSemaphoreGive(lock);return n;}
static void add(spot_t *s){s->watch=watch_match(s->call,&s->exp);bool beep=false;xSemaphoreTake(lock,portMAX_DELAY);ring[head]=*s;head=(head+1)%200;if(used<200)used++;total++;if(s->watch&&alarm_on){int64_t now=esp_timer_get_time();bool dup=false;for(int i=0;i<64;i++)if(recent[i].band==s->band&&!strcasecmp(recent[i].call,s->call)&&now-recent[i].time<900000000LL)dup=true;if(!dup){unsigned j=ri++%64;strcpy(recent[j].call,s->call);recent[j].band=s->band;recent[j].time=now;alerts++;beep=true;}}if(beep)audio_alarm_start();xSemaphoreGive(lock);}
static bool contains_ci(const char *s,const char *q){for(;*s;s++)if(!strncasecmp(s,q,strlen(q)))return true;return false;}
static void task(void *arg){(void)arg;for(;;){if(!wifi_net_connected()){state("Waiting for WiFi");vTaskDelay(pdMS_TO_TICKS(1000));continue;}station_settings_t cfg; station_settings_get(&cfg); state("Connecting");struct addrinfo hints={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM},*ai=NULL;if(getaddrinfo(cfg.host,cfg.port,&hints,&ai)!=0||!ai){state("DNS error");vTaskDelay(pdMS_TO_TICKS(5000));continue;}int fd=socket(ai->ai_family,ai->ai_socktype,ai->ai_protocol);struct timeval tv={.tv_sec=10};if(fd>=0){setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);int keep=1;setsockopt(fd,SOL_SOCKET,SO_KEEPALIVE,&keep,sizeof keep);}int rc=fd<0?-1:connect(fd,ai->ai_addr,ai->ai_addrlen);freeaddrinfo(ai);if(rc==0){state("TCP connected / login");char line[512],buf[256];size_t pos=0;int tel=0;unsigned char cmd=0;bool sent=false;int64_t start=esp_timer_get_time(),last=start;while(wifi_net_connected()){int n=recv(fd,buf,sizeof buf,0);if(n==0)break;if(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR)break;if(n>0)last=esp_timer_get_time();for(int i=0;i<n;i++){unsigned char c=buf[i];if(tel==1){if(c>=251&&c<=254){cmd=c;tel=2;}else if(c==250)tel=3;else tel=0;continue;}if(tel==2){unsigned char reply[]={255,(cmd==253||cmd==254)?252:254,c};send(fd,reply,3,0);tel=0;continue;}if(tel==3){if(c==255)tel=4;continue;}if(tel==4){tel=c==240?0:3;continue;}if(c==255){tel=1;continue;}if(c=='\n'||c=='\r'){line[pos]=0;spot_t s;if(dx_parse(line,&s)){add(&s);state("Receiving spots");}pos=0;}else if(c>=32&&c<127&&pos<sizeof line-1){line[pos++]=c;line[pos]=0;if(!sent&&(contains_ci(line,"login")||contains_ci(line,"callsign")||contains_ci(line,"call sign"))){char login[32]; snprintf(login,sizeof login,"%s\r\n",cfg.callsign);send(fd,login,strlen(login),0);sent=true;state("Login sent / waiting");}}}if(!sent&&esp_timer_get_time()-start>3000000){char login[32]; snprintf(login,sizeof login,"%s\r\n",cfg.callsign);send(fd,login,strlen(login),0);sent=true;state("Login sent / waiting");}if(esp_timer_get_time()-last>900000000LL)break;}}if(fd>=0)close(fd);state("Disconnected / retry");vTaskDelay(pdMS_TO_TICKS(5000));}}
void dx_start(void){lock=xSemaphoreCreateMutex();configASSERT(lock);configASSERT(xTaskCreate(task,"cluster",8192,NULL,4,NULL)==pdPASS);}
#endif
