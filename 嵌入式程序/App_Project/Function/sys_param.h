#ifndef __SYS_PARAM_H__
#define __SYS_PARAM_H__

#include "HeaderFiles.h"

#define APP_PARAM_FLASH_ADDR      0x08010000UL
#define APP_PARAM_FLASH_END       0x08010FFFUL
#define APP_PARAM_MAGIC           0x2026C1A5UL

typedef struct
{
  uint32_t magic;
  uint32_t sequence;
  uint16_t device_id;
  uint8_t baud_code;
  uint8_t report_interval_code;
  float ch0_ratio;
  float ch1_ratio;
  float ch0_threshold;
  float ch1_threshold;
  uint32_t crc32;
} app_param_t;

extern uint16_t g_device_id;
extern uint8_t g_baud_code;
extern uint8_t g_report_interval_code;
extern uint32_t g_report_interval_ms;
extern float g_ch0_ratio;
extern float g_ch1_ratio;
extern float g_ch0_threshold;
extern float g_ch1_threshold;

void Sys_Param_Init(void);
void Sys_Param_LoadDefault(void);
uint8_t Sys_Param_Save(void);
uint8_t Sys_Param_Load(void);
uint8_t Sys_Param_IsBaudCodeValid(uint8_t code);
uint32_t Sys_Param_BaudCodeToValue(uint8_t code);
uint8_t Sys_Param_SetBaudCode(uint8_t code);
uint8_t Sys_Param_SetReportInterval(uint8_t code);

#endif
