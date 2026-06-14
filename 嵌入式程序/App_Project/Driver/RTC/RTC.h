/************************************************************
 * 文件：rtc.h
 * 平台：CIMC IHD V1.0
 * 说明：RTC 驱动 — 时间读取和设置
 ************************************************************/
#ifndef __RTC_H
#define __RTC_H
#include "HeaderFiles.h"

#define DEC2BCD(d) ((((d)/10)<<4) | ((d)%10))

void RTC_Init(void);
void RTC_SetTime(uint8_t year, uint8_t month, uint8_t date,
                 uint8_t hour, uint8_t minute, uint8_t second);

extern rtc_parameter_struct rtc_initpara;

#endif
