#ifndef __SYSFUNCTION_H__
#define __SYSFUNCTION_H__

#include "HeaderFiles.h"

void System_Init(void);

void Sys_RS485_Task(void);
void Sys_Oled_Task(void);
void Sys_AdcDac_Task(void);
void Sys_ADC_Task_Run(void);
void Sys_Rtc_Task(void);
void Sys_LowPower_Task(void);
void Sys_AutoReport_Task(void);
void Sys_Alarm_Task(void);
void Sys_StartupHeartbeat_Task(void);
void Sys_StartupHeartbeat_Stop(void);

#endif

