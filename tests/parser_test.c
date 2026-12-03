#include "dx.h"
#include <assert.h>
#include <string.h>
int main(void){spot_t s;assert(dx_parse("DX de S57ABC: 28025.0 3Y0ABC CW 1745Z",&s));assert(s.band==10&&s.mode==1&&s.watch&&!strcmp(s.utc,"1745Z"));assert(dx_parse("DX de HA5ABC: 14074.0 JA1ABC FT8 1200Z",&s));assert(s.band==6&&s.mode==3&&!s.watch);assert(!dx_parse("login:",&s));assert(dx_parse("DX de 9A1ABC: 144300.0 DL1ABC SSB 1234Z",&s));assert(s.band==12&&s.mode==2);return 0;}
