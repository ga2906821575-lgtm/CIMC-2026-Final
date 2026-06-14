#ifndef __SYS_ADC_DAC_H__
#define __SYS_ADC_DAC_H__

#include "HeaderFiles.h"

extern uint16_t g_adc_value;
extern float    g_voltage;
extern uint16_t g_dac_value;
extern uint8_t  g_ch0_sample_ready;
extern uint8_t  g_ch1_sample_ready;
extern float    g_ch0_last_value;
extern float    g_ch1_last_value;

void Sys_AdcDac_Task(void);
void Sys_Dac_SetValue(uint16_t value);
uint8_t Sys_Dac_SaveLastValue(void);
void Sys_Dac_RestoreLastValue(void);
float Sys_Ch0_GetLatestValue(void);
float Sys_Ch1_GetLatestValue(void);
float Sys_ExtAdc_GetTemperature(void);
float Sys_ExtAdc_VoltageToResistance(float voltage);
float Sys_ExtAdc_ResistanceToTemperature(float resistance);

#endif
