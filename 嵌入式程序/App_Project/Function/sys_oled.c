#include "sys_oled.h"
#include "OLED.h"
#include "sys_autoreport.h"
#include "sys_alarm.h"

static char *Sys_Oled_StatusText(void)
{
  if (g_autoreport_enabled) {
    return "AutoSample";
  }
  if (g_alarm_active) {
    return "ALARM";
  }
  return "IDLE";
}

void Sys_Oled_Task(void)
{
  static uint8_t  oled_init_done = 0;
  static uint32_t last_tick = 0;
  uint32_t now = GetSysTick();

  if (!oled_init_done) {
    OLED_Init();
    OLED_Clear();
    OLED_ShowString(0, 0, (u8 *)"2026827482", 16);
    OLED_ShowString(0, 16, (u8 *)Sys_Oled_StatusText(), 16);
    OLED_Refresh();
    oled_init_done = 1;
    last_tick = now;
  }

  if (now - last_tick < 1000) return;
  last_tick = now;

  OLED_Clear();
  OLED_ShowString(0, 0, (u8 *)"2026827482", 16);
  OLED_ShowString(0, 16, (u8 *)Sys_Oled_StatusText(), 16);
  OLED_Refresh();
}
