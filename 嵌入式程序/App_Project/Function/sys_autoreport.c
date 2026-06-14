#include "sys_autoreport.h"
#include "protocol_frame.h"

#define AUTOREPORT_FRAME_TYPE_ACK 0x02U
#define AUTOREPORT_CONTENT_LEN    12U

uint8_t g_autoreport_enabled = 0;
uint32_t g_autoreport_last_ms = 0;

static uint8_t BcdToDecLocal(uint8_t value)
{
  return (uint8_t)(((value >> 4) * 10U) + (value & 0x0FU));
}

static uint8_t IsLeapYearLocal(uint16_t year)
{
  if ((year % 400U) == 0U) {
    return 1;
  }
  if ((year % 100U) == 0U) {
    return 0;
  }
  return ((year % 4U) == 0U);
}

static uint8_t DaysInMonthLocal(uint16_t year, uint8_t month)
{
  static const uint8_t days_table[12] = {
    31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U
  };

  if (month == 2U && IsLeapYearLocal(year)) {
    return 29U;
  }
  if (month < 1U || month > 12U) {
    return 31U;
  }
  return days_table[month - 1U];
}

static uint32_t DateTimeToUnixLocal(uint16_t year, uint8_t month, uint8_t day,
                                    uint8_t hour, uint8_t minute, uint8_t second)
{
  uint32_t days = 0;
  uint16_t y;
  uint8_t m;

  if (year < 1970U || month < 1U || month > 12U || day < 1U ||
      day > DaysInMonthLocal(year, month) || hour > 23U || minute > 59U || second > 59U) {
    return GetSysTick() / 1000U;
  }

  for (y = 1970U; y < year; y++) {
    days += IsLeapYearLocal(y) ? 366U : 365U;
  }
  for (m = 1U; m < month; m++) {
    days += DaysInMonthLocal(year, m);
  }
  days += (uint32_t)(day - 1U);

  return days * 86400U + (uint32_t)hour * 3600U + (uint32_t)minute * 60U + second;
}

static uint32_t Sys_AutoReport_GetTimestamp(void)
{
  uint16_t year;
  uint8_t month;
  uint8_t day;
  uint8_t hour;
  uint8_t minute;
  uint8_t second;

  rtc_current_time_get(&rtc_initpara);
  year = (uint16_t)(2000U + BcdToDecLocal(rtc_initpara.year));
  month = BcdToDecLocal(rtc_initpara.month);
  day = BcdToDecLocal(rtc_initpara.date);
  hour = BcdToDecLocal(rtc_initpara.hour);
  minute = BcdToDecLocal(rtc_initpara.minute);
  second = BcdToDecLocal(rtc_initpara.second);

  return DateTimeToUnixLocal(year, month, day, hour, minute, second);
}

void Sys_AutoReport_SendNow(void)
{
  uint8_t content[AUTOREPORT_CONTENT_LEN];
  uint8_t ascii_buf[PROTOCOL_MAX_ASCII_LEN];
  uint16_t ascii_len;
  float ch0_value;
  float ch1_value;

  ch0_value = Sys_Ch0_GetLatestValue() * g_ch0_ratio;
  ch1_value = Sys_Ch1_GetLatestValue() * g_ch1_ratio;

  Protocol_WriteU32BE(&content[0], Sys_AutoReport_GetTimestamp());
  Protocol_WriteFloatBE(&content[4], ch0_value);
  Protocol_WriteFloatBE(&content[8], ch1_value);

  ascii_len = Protocol_BuildAsciiFrame(g_device_id, AUTOREPORT_FRAME_TYPE_ACK,
                                       AUTOREPORT_CMD_START, content,
                                       AUTOREPORT_CONTENT_LEN,
                                       ascii_buf, sizeof(ascii_buf));
  if (ascii_len > 0U) {
    RS485_SendBytes(ascii_buf, ascii_len);
  }
}

void Sys_AutoReport_Start(void)
{
  g_autoreport_enabled = 1U;
  Sys_AutoReport_SendNow();
  g_autoreport_last_ms = GetSysTick();
}

void Sys_AutoReport_Stop(void)
{
  g_autoreport_enabled = 0U;
}

void Sys_AutoReport_Task(void)
{
  uint32_t now;

  if (!g_autoreport_enabled) {
    return;
  }

  now = GetSysTick();
  if (now - g_autoreport_last_ms >= g_report_interval_ms) {
    g_autoreport_last_ms = now;
    Sys_AutoReport_SendNow();
  }
}
