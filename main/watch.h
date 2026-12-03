#pragma once
#include <stdbool.h>
#include <stddef.h>
void watch_init(void);
void watch_get(char *out, size_t n, bool *prefix, bool *exp);
void watch_save(const char *list, bool prefix, bool exp);
bool watch_match(const char *call, bool *exp);
void watch_status(char *out, size_t n);

#include <time.h>
void watch_refresh(void);
int watch_snapshot(int offset,char out[][20],int max,int *total,time_t *updated);
