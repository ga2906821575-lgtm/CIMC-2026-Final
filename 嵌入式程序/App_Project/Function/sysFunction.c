#include "HeaderFiles.h"
#include "protocol_cmd.h"

static uint32_t g_startup_heartbeat_base_ms = 0;
static uint8_t g_startup_heartbeat_sent_mask = 0;

void System_Init(void)
{
  systick_config();
  LED_Init();
  Sys_Param_Init();
  RS485_Init();
  g_startup_heartbeat_base_ms = GetSysTick();
  g_startup_heartbeat_sent_mask = 0;
  OLED_Init();
  ADC_Init();
  DAC_Init();
  RTC_Init();
  Sys_Dac_RestoreLastValue();
  Sys_ADC_Task_Init();
}

void Sys_StartupHeartbeat_Task(void)
{
  uint32_t elapsed;

  if (g_rs485_rx_seen == 1U) {
    Sys_StartupHeartbeat_Stop();
    return;
  }

  if (g_startup_heartbeat_sent_mask == 0x07U) {
    return;
  }

  elapsed = GetSysTick() - g_startup_heartbeat_base_ms;
  if ((g_startup_heartbeat_sent_mask & 0x01U) == 0U && elapsed >= 500U) {
    Protocol_SendHeartbeat();
    g_startup_heartbeat_sent_mask |= 0x01U;
  }
  if ((g_startup_heartbeat_sent_mask & 0x02U) == 0U && elapsed >= 1500U) {
    Protocol_SendHeartbeat();
    g_startup_heartbeat_sent_mask |= 0x02U;
  }
  if ((g_startup_heartbeat_sent_mask & 0x04U) == 0U && elapsed >= 3000U) {
    Protocol_SendHeartbeat();
    g_startup_heartbeat_sent_mask |= 0x04U;
  }
}

void Sys_StartupHeartbeat_Stop(void)
{
  g_startup_heartbeat_sent_mask = 0x07U;
}

