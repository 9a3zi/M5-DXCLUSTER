#pragma once
#include <stdbool.h>
typedef struct { char call[20], spotter[20], utc[6], comment[96]; double khz; int band, mode; bool watch, exp; } spot_t;
extern const char *const bands[], *const modes[];
bool dx_parse(const char *line, spot_t *s);
void dx_start(void);
int dx_snapshot(spot_t *out, int max, unsigned band, unsigned mode, int skip, bool only_watch);
void dx_status(char *out, int size, unsigned *count, unsigned *alerts);
void dx_alarm(bool enabled);
