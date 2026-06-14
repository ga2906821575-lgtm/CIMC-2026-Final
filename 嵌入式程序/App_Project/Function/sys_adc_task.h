#ifndef __SYS_ADC_TASK_H__
#define __SYS_ADC_TASK_H__

#include "HeaderFiles.h"

extern int16_t g_extadc_raw;
extern float   g_extadc_voltage;
extern uint8_t g_extadc_valid;

void Sys_ADC_Task_Init(void);
void Sys_ADC_Task_Run(void);
int16_t Sys_ADC_GetRaw(void);
float Sys_ADC_GetVoltage(void);

#endif
