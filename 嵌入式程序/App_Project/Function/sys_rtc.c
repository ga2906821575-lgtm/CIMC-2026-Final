#include "sys_rtc.h"
#include "RTC.h"

uint8_t g_rtc_hour = 0;
uint8_t g_rtc_min  = 0;
uint8_t g_rtc_sec  = 0;
uint8_t g_rtc_ok   = 1;

void Sys_Rtc_Task(void)
{
  static uint32_t last_tick = 0;

  if (!g_rtc_ok)
    return;

  if (GetSysTick() - last_tick < 1000)
    return;

  last_tick = GetSysTick();

  rtc_current_time_get(&rtc_initpara);

  g_rtc_hour = rtc_initpara.hour;
  g_rtc_min  = rtc_initpara.minute;
  g_rtc_sec  = rtc_initpara.second;
}
