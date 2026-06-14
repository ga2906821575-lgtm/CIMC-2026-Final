#ifndef __SYS_LOWPOWER_H__
#define __SYS_LOWPOWER_H__

#include "HeaderFiles.h"

extern uint8_t  g_lowpower_state;
extern uint32_t g_lowpower_enter_count;
extern uint32_t g_lowpower_wake_count;
extern uint8_t  g_lowpower_last_wakeup_source;
extern volatile uint8_t g_sleep_request;
extern volatile uint8_t g_rtc_wakeup_flag;

void Sys_Sleep_Request(void);
void Sys_LowPower_Task(void);
void Sys_Sleep_RtcWakeupIrqHandler(void);

#endif
