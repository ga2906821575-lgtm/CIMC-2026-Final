#ifndef __SYS_RTC_H__
#define __SYS_RTC_H__

#include "HeaderFiles.h"

extern uint8_t g_rtc_hour;
extern uint8_t g_rtc_min;
extern uint8_t g_rtc_sec;
extern uint8_t g_rtc_ok;

void Sys_Rtc_Task(void);

#endif
