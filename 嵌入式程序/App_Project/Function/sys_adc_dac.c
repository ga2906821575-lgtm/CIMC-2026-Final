#include "sys_adc_dac.h"
#include "sys_adc_task.h"
#include "adc.h"
#include "dac.h"
#include <math.h>
#include <stdio.h>

#define DAC_LAST_MAGIC 0x20260301UL
#define EXTADC_CAL_V1  1.0768f
#define EXTADC_CAL_R1  100.0f
#define EXTADC_CAL_V2  1.5110f
#define EXTADC_CAL_R2  140.0f
#define PT100_R0       100.0f
#define PT100_A        3.9083e-3f
#define PT100_B       -5.775e-7f

uint16_t g_adc_value = 0;
float    g_voltage   = 0.0f;
uint16_t g_dac_value = 0;
uint8_t  g_ch0_sample_ready = 0;
uint8_t  g_ch1_sample_ready = 0;
float    g_ch0_last_value = 0.0f;
float    g_ch1_last_value = 0.0f;

static void Sys_Ch0_SampleNow(void)
{
  g_adc_value = ADC_Read_Value();
  g_voltage = g_adc_value * 3.3f / 4095.0f;
  g_ch0_last_value = g_voltage;
  g_ch0_sample_ready = 1U;
}

static void Sys_Ch1_UpdateFromDac(void)
{
  g_ch1_last_value = (float)g_dac_value * 3.3f / 4095.0f;
  g_ch1_sample_ready = 1U;
}

void Sys_Dac_SetValue(uint16_t value)
{
  if (value > 4095U) {
    value = 4095U;
  }

  g_dac_value = value;
  DAC_Output_Value(value);
  Sys_Ch1_UpdateFromDac();
}

uint8_t Sys_Dac_SaveLastValue(void)
{
  rcu_periph_clock_enable(RCU_PMU);
  pmu_backup_write_enable();
  RTC_BKP5 = DAC_LAST_MAGIC;
  RTC_BKP6 = g_dac_value;
  return 1U;
}

void Sys_Dac_RestoreLastValue(void)
{
  uint16_t value;

  if (RTC_BKP5 != DAC_LAST_MAGIC) {
    return;
  }

  value = (uint16_t)(RTC_BKP6 & 0x0FFFU);
  Sys_Dac_SetValue(value);
}

float Sys_Ch0_GetLatestValue(void)
{
  if (!g_ch0_sample_ready) {
    Sys_Ch0_SampleNow();
  }
  return g_ch0_last_value;
}

float Sys_Ch1_GetLatestValue(void)
{
  if (!g_ch1_sample_ready) {
    Sys_Ch1_UpdateFromDac();
  }
  return g_ch1_last_value;
}

float Sys_ExtAdc_VoltageToResistance(float voltage)
{
  const float k = (EXTADC_CAL_R2 - EXTADC_CAL_R1) / (EXTADC_CAL_V2 - EXTADC_CAL_V1);
  const float b = EXTADC_CAL_R1 - k * EXTADC_CAL_V1;

  return k * voltage + b;
}

float Sys_ExtAdc_ResistanceToTemperature(float resistance)
{
  float ratio;
  float discriminant;

  ratio = resistance / PT100_R0;
  discriminant = PT100_A * PT100_A - 4.0f * PT100_B * (1.0f - ratio);
  if (discriminant < 0.0f) {
    return 0.0f;
  }

  return (-PT100_A + sqrtf(discriminant)) / (2.0f * PT100_B);
}

float Sys_ExtAdc_GetTemperature(void)
{
  float voltage;
  float resistance;

  voltage = Sys_ADC_GetVoltage();
  resistance = Sys_ExtAdc_VoltageToResistance(voltage);
  return Sys_ExtAdc_ResistanceToTemperature(resistance);
}

void Sys_AdcDac_Task(void)
{
  static uint32_t last_tick = 0;

  if (GetSysTick() - last_tick < 500) return;
  last_tick = GetSysTick();

  Sys_Ch0_SampleNow();
  Sys_Ch1_UpdateFromDac();
}
