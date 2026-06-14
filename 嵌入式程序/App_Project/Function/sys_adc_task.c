#include "sys_adc_task.h"
#include "gd30ad3344.h"

int16_t g_extadc_raw = 0;
float   g_extadc_voltage = 0.0f;
uint8_t g_extadc_valid = 0;

void Sys_ADC_Task_Init(void)
{
  GD30AD3344_Init();
}

void Sys_ADC_Task_Run(void)
{
  static uint32_t last_tick = 0;
  uint32_t now = GetSysTick();

  if (now - last_tick < 500) return;
  last_tick = now;

  g_extadc_raw = GD30AD3344_ReadRaw_AIN0();
  g_extadc_voltage = GD30AD3344_RawToVoltage(g_extadc_raw);
  g_extadc_valid = 1;
}

int16_t Sys_ADC_GetRaw(void)
{
  return g_extadc_raw;
}

float Sys_ADC_GetVoltage(void)
{
  return g_extadc_voltage;
}
