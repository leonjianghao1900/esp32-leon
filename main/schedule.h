#pragma once
#include <stdint.h>
#define PERIODS 10
typedef struct {uint8_t count; char name[PERIODS][19];} school_day;
void schedule_start(void);
uint32_t schedule_read(int index, school_day *day);
