#include "sys_alarm.h"

uint8_t g_alarm_mode = ALARM_MODE_ACTIVE;
uint8_t g_alarm_active = 0;

static alarm_record_t g_alarm_records[ALARM_RECORD_MAX];
static uint8_t g_alarm_write_index = 0;
static uint8_t g_alarm_count = 0;
static uint8_t g_ch0_alarm_latched = 0;
static uint8_t g_ch1_alarm_latched = 0;
static uint8_t s_alarm_output_suppress = 0;
static uint32_t s_alarm_output_suppress_until = 0;
static char s_alarm_query_buf[512];

static uint8_t Sys_Alarm_RecordValid(const alarm_record_t *record);

static uint8_t Sys_Alarm_OutputSuppressed(void)
{
  uint32_t now;

  if (s_alarm_output_suppress) {
    return 1U;
  }

  if (s_alarm_output_suppress_until == 0UL) {
    return 0U;
  }

  now = GetSysTick();
  if ((int32_t)(s_alarm_output_suppress_until - now) > 0) {
    return 1U;
  }

  s_alarm_output_suppress_until = 0UL;
  return 0U;
}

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

static uint32_t Sys_Alarm_GetTimestamp(void)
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

static void Sys_Alarm_FormatTime(uint32_t timestamp, char *buf, uint16_t buf_len)
{
  uint32_t days = timestamp / 86400UL;
  uint32_t rem = timestamp % 86400UL;
  uint16_t year = 1970U;
  uint8_t month = 1U;
  uint8_t day;
  uint8_t hour;
  uint8_t minute;
  uint8_t second;
  uint32_t year_days;
  uint8_t month_days;

  hour = (uint8_t)(rem / 3600UL);
  rem %= 3600UL;
  minute = (uint8_t)(rem / 60UL);
  second = (uint8_t)(rem % 60UL);

  while (1) {
    year_days = IsLeapYearLocal(year) ? 366UL : 365UL;
    if (days < year_days) {
      break;
    }
    days -= year_days;
    year++;
  }

  while (1) {
    month_days = DaysInMonthLocal(year, month);
    if (days < month_days) {
      break;
    }
    days -= month_days;
    month++;
  }

  day = (uint8_t)(days + 1UL);
  snprintf(buf, buf_len, "%04u-%02u-%02u %02u:%02u:%02u",
           year, month, day, hour, minute, second);
}

static uint16_t Sys_Alarm_FormatRecordLine(const alarm_record_t *record,
                                           char *buf, uint16_t buf_len)
{
  char time_buf[24];
  const char *channel_name;
  int len;

  if (!Sys_Alarm_RecordValid(record)) {
    return 0;
  }
  if (buf == 0 || buf_len < 4U) {
    return 0;
  }

  memset(buf, 0, buf_len);
  channel_name = (record->channel == 0U) ? "CH0" : "CH1";
  Sys_Alarm_FormatTime(record->timestamp, time_buf, sizeof(time_buf));
  len = snprintf(buf, buf_len, "%s|%s|%.2f|%.2f;\r\n",
                 time_buf, channel_name,
                 record->threshold, record->value);

  if (len <= 0 || (uint16_t)len >= buf_len) {
    return 0;
  }

  return (uint16_t)strlen(buf);
}

static void Sys_Alarm_SendRecordString(const alarm_record_t *record)
{
  char line_buf[96];
  uint16_t len;

  len = Sys_Alarm_FormatRecordLine(record, line_buf, sizeof(line_buf));
  if (len > 0U) {
    RS485_SendBytes((uint8_t *)line_buf, len);
  }
}

static uint8_t Sys_Alarm_FloatValid(float value)
{
  if (value != value) {
    return 0;
  }
  if (value < -100000.0f || value > 100000.0f) {
    return 0;
  }
  return 1;
}

static uint8_t Sys_Alarm_RecordValid(const alarm_record_t *record)
{
  if (record == 0) {
    return 0;
  }
  if (record->timestamp == 0UL) {
    return 0;
  }
  if (record->channel > 1U) {
    return 0;
  }
  if (record->status != 1U) {
    return 0;
  }
  if (!Sys_Alarm_FloatValid(record->value) ||
      !Sys_Alarm_FloatValid(record->threshold)) {
    return 0;
  }
  return 1;
}

static void Sys_Alarm_AddRecord(uint8_t channel, float value, float threshold)
{
  alarm_record_t *record;
  uint32_t timestamp;

  if (channel > 1U) {
    return;
  }
  if (!Sys_Alarm_FloatValid(value) || !Sys_Alarm_FloatValid(threshold)) {
    return;
  }

  timestamp = Sys_Alarm_GetTimestamp();
  if (timestamp == 0UL) {
    return;
  }

  record = &g_alarm_records[g_alarm_write_index];
  memset(record, 0, sizeof(alarm_record_t));
  record->timestamp = timestamp;
  record->channel = channel;
  record->status = 1U;
  record->value = value;
  record->threshold = threshold;

  g_alarm_write_index++;
  if (g_alarm_write_index >= ALARM_RECORD_MAX) {
    g_alarm_write_index = 0;
  }
  if (g_alarm_count < ALARM_RECORD_MAX) {
    g_alarm_count++;
  }

  if (g_alarm_mode == ALARM_MODE_ACTIVE &&
      !g_autoreport_enabled &&
      !Sys_Alarm_OutputSuppressed()) {
    Sys_Alarm_SendRecordString(record);
  }
}

uint8_t Sys_Alarm_SetMode(uint8_t mode)
{
  if (mode != ALARM_MODE_ACTIVE && mode != ALARM_MODE_PASSIVE) {
    return 0;
  }

  g_alarm_mode = mode;
  return 1;
}

void Sys_Alarm_SuppressActiveOutput(uint32_t duration_ms)
{
  if (duration_ms == 0UL) {
    return;
  }

  s_alarm_output_suppress_until = GetSysTick() + duration_ms;
}

void Sys_Alarm_PrepareForOta(void)
{
  g_alarm_mode = ALARM_MODE_PASSIVE;
  s_alarm_output_suppress = 1U;
  s_alarm_output_suppress_until = 0UL;
}

void Sys_Alarm_Clear(void)
{
  float ch0_value;
  float ch1_value;

  memset(g_alarm_records, 0, sizeof(g_alarm_records));
  g_alarm_write_index = 0;
  g_alarm_count = 0;

  ch0_value = g_voltage * g_ch0_ratio;
  ch1_value = ((float)g_dac_value * 3.3f / 4095.0f) * g_ch1_ratio;
  g_ch0_alarm_latched = (ch0_value > g_ch0_threshold) ? 1U : 0U;
  g_ch1_alarm_latched = (ch1_value > g_ch1_threshold) ? 1U : 0U;
  g_alarm_active = (g_ch0_alarm_latched || g_ch1_alarm_latched) ? 1U : 0U;
}

void Sys_Alarm_SendRecords(void)
{
  uint8_t i;
  uint8_t index;
  uint8_t sent_count = 0;
  const uint8_t empty[] = "empty\r\n";
  uint16_t offset = 0;
  uint16_t len;
  char line_buf[96];
  alarm_record_t *record;

  if (g_alarm_count == 0U) {
    RS485_SendBytes((uint8_t *)empty, sizeof(empty) - 1U);
    return;
  }

  memset(s_alarm_query_buf, 0, sizeof(s_alarm_query_buf));

  for (i = 0; i < g_alarm_count && i < 10U; i++) {
    if (g_alarm_write_index > i) {
      index = (uint8_t)(g_alarm_write_index - 1U - i);
    } else {
      index = (uint8_t)(ALARM_RECORD_MAX + g_alarm_write_index - 1U - i);
    }

    record = &g_alarm_records[index];
    if (Sys_Alarm_RecordValid(record)) {
      len = Sys_Alarm_FormatRecordLine(record, line_buf, sizeof(line_buf));
      if (len == 0U) {
        continue;
      }
      if (len >= (sizeof(s_alarm_query_buf) - offset)) {
        break;
      }
      memcpy(&s_alarm_query_buf[offset], line_buf, len);
      offset = (uint16_t)(offset + len);
      sent_count++;
    }
  }

  if (sent_count == 0U || offset == 0U) {
    RS485_SendBytes((uint8_t *)empty, sizeof(empty) - 1U);
    return;
  }

  RS485_SendBytes((uint8_t *)s_alarm_query_buf, (uint16_t)strlen(s_alarm_query_buf));
}

void Sys_Alarm_Task(void)
{
  static uint32_t last_tick = 0;
  uint32_t now = GetSysTick();
  float ch0_value;
  float ch1_value;

  if (now - last_tick < 500U) {
    return;
  }
  last_tick = now;

  ch0_value = g_voltage * g_ch0_ratio;
  ch1_value = ((float)g_dac_value * 3.3f / 4095.0f) * g_ch1_ratio;

  if (ch0_value > g_ch0_threshold) {
    if (!g_ch0_alarm_latched) {
      Sys_Alarm_AddRecord(0U, ch0_value, g_ch0_threshold);
      g_ch0_alarm_latched = 1U;
    }
  } else {
    g_ch0_alarm_latched = 0U;
  }

  if (ch1_value > g_ch1_threshold) {
    if (!g_ch1_alarm_latched) {
      Sys_Alarm_AddRecord(1U, ch1_value, g_ch1_threshold);
      g_ch1_alarm_latched = 1U;
    }
  } else {
    g_ch1_alarm_latched = 0U;
  }

  g_alarm_active = (g_ch0_alarm_latched || g_ch1_alarm_latched) ? 1U : 0U;
}
