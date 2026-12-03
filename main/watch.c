#include "watch.h"
#include "net_cfg.h"
#include "wifi_net.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "nvs.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
static TaskHandle_t fetch_handle;
static time_t last_ok;
static SemaphoreHandle_t mu;
static char list[256]=DX_WATCH, calls[256][20];
static int count;
static bool prefix_on=true, exp_on=true;
static char status[48]="NG3K: waiting";
void watch_get(char *out,size_t n,bool *p,bool *e){xSemaphoreTake(mu,portMAX_DELAY);snprintf(out,n,"%s",list);*p=prefix_on;*e=exp_on;xSemaphoreGive(mu);}
void watch_save(const char *s,bool p,bool e){xSemaphoreTake(mu,portMAX_DELAY);snprintf(list,sizeof list,"%s",s);prefix_on=p;exp_on=e;xSemaphoreGive(mu);nvs_handle_t h;if(nvs_open("dxwatch",NVS_READWRITE,&h)==ESP_OK){nvs_set_str(h,"list",s);nvs_set_u8(h,"prefix",p);nvs_set_u8(h,"exp",e);nvs_commit(h);nvs_close(h);}}
bool watch_match(const char *call,bool *exp){bool hit=false;*exp=false;xSemaphoreTake(mu,portMAX_DELAY);if(prefix_on){char tmp[256];strcpy(tmp,list);char *save=NULL;for(char *t=strtok_r(tmp,", ;\n",&save);t;t=strtok_r(NULL,", ;\n",&save)){size_t k=strlen(t);if(k&&t[k-1]=='*')k--;if(k&&!strncasecmp(t,call,k))hit=true;}}if(exp_on){for(int i=0;i<count;i++){if(!strcasecmp(calls[i],call)){*exp=true;break;}}}xSemaphoreGive(mu);return hit||*exp;}
void watch_status(char *out,size_t n){xSemaphoreTake(mu,portMAX_DELAY);snprintf(out,n,"%s",status);xSemaphoreGive(mu);}
/* Extract visible text, keeping whitespace at HTML tag boundaries. */
static int parse(char *html,char out[256][20]){char *r=html,*w=html;while(*r){if(*r=='<'){while(*r&&*r!='>')r++;if(*r)r++;*w++=' ';}else *w++=*r++;}*w=0;int n=0;char *p=html;while((p=strstr(p,"Callsign:"))!=NULL&&n<256){p+=9;while(isspace((unsigned char)*p))p++;char token[20];size_t k=0;while(isalnum((unsigned char)*p)||*p=='/'){if(k<sizeof token-1)token[k++]=toupper((unsigned char)*p);p++;}token[k]=0;bool digit=false,letter=false;for(size_t i=0;i<k;i++){if(isdigit((unsigned char)token[i]))digit=true;if(isalpha((unsigned char)token[i]))letter=true;}if(k>=3&&digit&&letter&&isalpha((unsigned char)token[k-1])){snprintf(out[n++],20,"%s",token);}}return n;}
static void fetch_task(void *arg){(void)arg;for(;;){if(!wifi_net_connected()||!wifi_net_time_ok()){vTaskDelay(pdMS_TO_TICKS(5000));continue;}char *buf=malloc(131073);char (*fresh)[20]=calloc(256,20);int n=0;bool ok=false;if(buf&&fresh){esp_http_client_config_t cfg={.url="https://www.ng3k.com/Misc/adxoplain.html",.crt_bundle_attach=esp_crt_bundle_attach,.timeout_ms=15000,.buffer_size=2048};esp_http_client_handle_t h=esp_http_client_init(&cfg);if(h){if(esp_http_client_open(h,0)==ESP_OK){esp_http_client_fetch_headers(h);int used=0,k;while(used<131072&&(k=esp_http_client_read(h,buf+used,131072-used))>0)used+=k;buf[used]=0;if(esp_http_client_get_status_code(h)==200&&esp_http_client_is_complete_data_received(h)&&used<131072){n=parse(buf,fresh);ok=n>0;}esp_http_client_close(h);}esp_http_client_cleanup(h);}}xSemaphoreTake(mu,portMAX_DELAY);if(ok){memcpy(calls,fresh,n*20);count=n;last_ok=time(NULL);snprintf(status,sizeof status,"NG3K: %d calls",count);}else snprintf(status,sizeof status,"NG3K: retry (%d cached)",count);xSemaphoreGive(mu);free(buf);free(fresh);ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(ok?21600000:300000));}}
void watch_init(void){mu=xSemaphoreCreateMutex();configASSERT(mu);nvs_handle_t h;if(nvs_open("dxwatch",NVS_READONLY,&h)==ESP_OK){size_t n=sizeof list;uint8_t v;if(nvs_get_str(h,"list",list,&n)!=ESP_OK)snprintf(list,sizeof list,"%s",DX_WATCH);if(nvs_get_u8(h,"prefix",&v)==ESP_OK)prefix_on=v;if(nvs_get_u8(h,"exp",&v)==ESP_OK)exp_on=v;nvs_close(h);}configASSERT(xTaskCreate(fetch_task,"ng3k",8192,NULL,3,&fetch_handle)==pdPASS);}

void watch_refresh(void){if(fetch_handle)xTaskNotifyGive(fetch_handle);}
int watch_snapshot(int offset,char out[][20],int max,int *total,time_t *updated){
 xSemaphoreTake(mu,portMAX_DELAY);*total=count;*updated=last_ok;
 int n=0;while(n<max&&offset+n<count){memcpy(out[n],calls[offset+n],20);n++;}
 xSemaphoreGive(mu);return n;
}
