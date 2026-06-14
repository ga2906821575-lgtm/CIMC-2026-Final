#ifndef __SYS_ALARM_H__
#define __SYS_ALARM_H__

#include "HeaderFiles.h"

#define ALARM_MODE_ACTIVE       0x01U
#define ALARM_MODE_PASSIVE      0x02U
#define ALARM_RECORD_MAX        16U

typedef struct
{
  uint32_t timestamp;
  uint8_t channel;
  uint8_t status;
  float value;
  float threshold;
} alarm_record_t;

extern uint8_t g_alarm_mode;
extern uint8_t g_alarm_active;

void Sys_Alarm_Task(void);
void Sys_Alarm_Clear(void);
uint8_t Sys_Alarm_SetMode(uint8_t mode);
void Sys_Alarm_SuppressActiveOutput(uint32_t duration_ms);
void Sys_Alarm_PrepareForOta(void);
void Sys_Alarm_SendRecords(void);

#endif
