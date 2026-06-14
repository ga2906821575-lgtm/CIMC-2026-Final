#include "protocol_cmd.h"
#include "protocol_frame.h"
#include "rs485.h"
#include "systick.h"
#include "sys_adc_dac.h"
#include "sys_adc_task.h"
#include "sys_param.h"
#include "sys_autoreport.h"
#include "sys_alarm.h"
#include "sys_lowpower.h"
#include "sysFunction.h"
#include "RTC.h"
#include "gd32f4xx.h"

#define CMD_REBOOT              0x0101U
#define CMD_QUERY_VERSION       0x0104U
#define CMD_SET_TIME            0x0105U
#define CMD_QUERY_TIME          0x0106U
#define CMD_QUERY_DEVICE_ID     0x0111U
#define CMD_QUERY_BAUDRATE      0x0112U
#define CMD_SET_DEVICE_ID       0x01A1U
#define CMD_SET_BAUDRATE        0x01A2U
#define CMD_QUERY_CH0           0x0201U
#define CMD_QUERY_CH1           0x0202U
#define CMD_QUERY_EXT_ADC       0x0221U
#define CMD_SET_CH0_RATIO       0x0241U
#define CMD_SET_CH1_RATIO       0x0242U
#define CMD_SET_REPORT_INTERVAL 0x0261U
#define CMD_SET_DAC             0x0301U
#define CMD_START_AUTOREPORT    0x0302U
#define CMD_STOP_AUTOREPORT     0x0303U
#define CMD_SLEEP_WAKEUP        0x03AAU
#define CMD_OTA_REQUEST         0x0501U
#define CMD_READ_ALL_THRESHOLD  0x0400U
#define CMD_READ_CH0_THRESHOLD  0x0401U
#define CMD_READ_CH1_THRESHOLD  0x0402U
#define CMD_SET_CH0_THRESHOLD   0x0411U
#define CMD_SET_CH1_THRESHOLD   0x0412U
#define CMD_SET_ALARM_MODE      0x0601U
#define CMD_QUERY_ALARM_RECORD  0x0602U
#define CMD_CLEAR_ALARM_RECORD  0x0603U
#define CMD_BROADCAST_FIND      0xFFFFU
#define CMD_BROADCAST_REPLY     0x8888U
#define CMD_ERROR               0xEEEEU

#define FRAME_TYPE_CMD          0x01U
#define FRAME_TYPE_ACK          0x02U
#define FRAME_TYPE_HEARTBEAT    0x05U
#define FRAME_TYPE_ERROR        0xFFU

#define RATIO_MIN               0.01f
#define RATIO_MAX               100.0f

#define OTA_BOOT_FLAG_MAGIC     0x20260501UL
static uint32_t g_protocol_time_shadow = 0;

static void Protocol_SetOtaBootFlag(void)
{
  rcu_periph_clock_enable(RCU_PMU);
  pmu_backup_write_enable();
  RTC_BKP0 = OTA_BOOT_FLAG_MAGIC;
  RTC_BKP7 = OTA_BOOT_FLAG_MAGIC;
}

static uint8_t BcdToDec(uint8_t value)
{
  return (uint8_t)(((value >> 4) * 10U) + (value & 0x0FU));
}

static uint8_t IsLeapYear(uint16_t year)
{
  if ((year % 400U) == 0U) {
    return 1;
  }
  if ((year % 100U) == 0U) {
    return 0;
  }
  return ((year % 4U) == 0U);
}

static uint8_t DaysInMonth(uint16_t year, uint8_t month)
{
  static const uint8_t days_table[12] = {
    31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U
  };

  if (month == 2U && IsLeapYear(year)) {
    return 29U;
  }
  if (month < 1U || month > 12U) {
    return 31U;
  }
  return days_table[month - 1U];
}

static void UnixToDateTime(uint32_t timestamp, uint16_t *year, uint8_t *month,
                           uint8_t *day, uint8_t *hour, uint8_t *minute,
                           uint8_t *second)
{
  uint32_t days = timestamp / 86400U;
  uint32_t rem = timestamp % 86400U;
  uint16_t y = 1970U;
  uint8_t m = 1U;
  uint32_t year_days;
  uint8_t month_days;

  *hour = (uint8_t)(rem / 3600U);
  rem %= 3600U;
  *minute = (uint8_t)(rem / 60U);
  *second = (uint8_t)(rem % 60U);

  while (1) {
    year_days = IsLeapYear(y) ? 366U : 365U;
    if (days < year_days) {
      break;
    }
    days -= year_days;
    y++;
  }

  while (1) {
    month_days = DaysInMonth(y, m);
    if (days < month_days) {
      break;
    }
    days -= month_days;
    m++;
  }

  *year = y;
  *month = m;
  *day = (uint8_t)(days + 1U);
}

static uint32_t DateTimeToUnix(uint16_t year, uint8_t month, uint8_t day,
                               uint8_t hour, uint8_t minute, uint8_t second)
{
  uint32_t days = 0;
  uint16_t y;
  uint8_t m;

  if (year < 1970U || month < 1U || month > 12U || day < 1U ||
      day > DaysInMonth(year, month) || hour > 23U || minute > 59U || second > 59U) {
    return g_protocol_time_shadow + (GetSysTick() / 1000U);
  }

  for (y = 1970U; y < year; y++) {
    days += IsLeapYear(y) ? 366U : 365U;
  }
  for (m = 1U; m < month; m++) {
    days += DaysInMonth(year, m);
  }
  days += (uint32_t)(day - 1U);

  return days * 86400U + (uint32_t)hour * 3600U + (uint32_t)minute * 60U + second;
}

static uint32_t ReadU32BE(const uint8_t *buf)
{
  return ((uint32_t)buf[0] << 24) |
         ((uint32_t)buf[1] << 16) |
         ((uint32_t)buf[2] << 8) |
         (uint32_t)buf[3];
}

static float ReadFloatBE(const uint8_t *buf)
{
  union {
    float f;
    uint32_t u;
  } data;

  data.u = ReadU32BE(buf);
  return data.f;
}

static float LimitRatio(float value)
{
  if (value != value) {
    return 1.0f;
  }
  if (value < RATIO_MIN) {
    return RATIO_MIN;
  }
  if (value > RATIO_MAX) {
    return RATIO_MAX;
  }
  return value;
}

static void Protocol_SendFrame(uint8_t frame_type, uint16_t cmd,
                               const uint8_t *content, uint8_t content_len)
{
  uint8_t ascii_buf[PROTOCOL_MAX_ASCII_LEN];
  uint16_t ascii_len;

  ascii_len = Protocol_BuildAsciiFrame(g_device_id, frame_type, cmd,
                                       content, content_len,
                                       ascii_buf, sizeof(ascii_buf));
  if (ascii_len > 0U) {
    RS485_SendBytes(ascii_buf, ascii_len);
  }
}

static void Protocol_SendError(void)
{
  Protocol_SendFrame(FRAME_TYPE_ERROR, CMD_ERROR, 0, 0);
}

static void Protocol_SendOk(uint16_t cmd)
{
  uint8_t content[1];

  content[0] = 0xFFU;
  Protocol_SendFrame(FRAME_TYPE_ACK, cmd, content, 1);
}

void Protocol_SendHeartbeat(void)
{
  Protocol_SendFrame(FRAME_TYPE_HEARTBEAT, CMD_BROADCAST_REPLY, 0, 0);
}

uint8_t Protocol_HandleAsciiFrame(const uint8_t *ascii, uint16_t ascii_len)
{
  protocol_frame_t frame;
  protocol_parse_result_t result;
  uint8_t content[8];
  uint32_t timestamp;
  uint16_t year;
  uint8_t month;
  uint8_t day;
  uint8_t hour;
  uint8_t minute;
  uint8_t second;
  uint16_t dac_value;
  uint16_t new_device_id;
  uint16_t old_device_id;
  uint8_t new_baud_code;
  uint8_t old_baud_code;
  float param_value;

  if (!Protocol_IsMaybeAsciiFrame(ascii, ascii_len)) {
    return 0;
  }

  result = Protocol_ParseAsciiFrame(ascii, ascii_len, &frame);
  if (result == PROTOCOL_PARSE_IGNORE) {
    return 1;
  }
  if (result != PROTOCOL_PARSE_OK) {
    if (g_autoreport_enabled) {
      return 1;
    }
    Protocol_SendError();
    return 1;
  }

  Sys_StartupHeartbeat_Stop();

  if (g_autoreport_enabled &&
      frame.cmd != CMD_START_AUTOREPORT &&
      frame.cmd != CMD_STOP_AUTOREPORT) {
    return 1;
  }

  if (frame.frame_type == FRAME_TYPE_HEARTBEAT && frame.cmd == CMD_BROADCAST_FIND) {
    Protocol_SendHeartbeat();
    return 1;
  }

  if (frame.frame_type != FRAME_TYPE_CMD) {
    Protocol_SendError();
    return 1;
  }

  if (frame.cmd == CMD_START_AUTOREPORT) {
    Sys_AutoReport_Start();
    return 1;
  }

  if (frame.cmd == CMD_STOP_AUTOREPORT) {
    Sys_AutoReport_Stop();
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SET_ALARM_MODE) {
    if (frame.content_len != 1U || !Sys_Alarm_SetMode(frame.content[0])) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_ALARM_RECORD) {
    Sys_Alarm_SendRecords();
    return 1;
  }

  if (frame.cmd == CMD_CLEAR_ALARM_RECORD) {
    Sys_Alarm_Clear();
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_DEVICE_ID) {
    content[0] = (uint8_t)(g_device_id >> 8);
    content[1] = (uint8_t)g_device_id;
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 2);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_VERSION) {
    content[0] = 0x02U;
    content[1] = 0x00U;
    content[2] = 0x01U;
    content[3] = 0x00U;
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_BAUDRATE) {
    content[0] = g_baud_code;
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 1);
    return 1;
  }

  if (frame.cmd == CMD_SET_DEVICE_ID) {
    if (frame.content_len != 2U) {
      Protocol_SendError();
      return 1;
    }
    new_device_id = ((uint16_t)frame.content[0] << 8) | frame.content[1];
    if (new_device_id == 0U || new_device_id == PROTOCOL_BROADCAST_ID) {
      Protocol_SendError();
      return 1;
    }

    old_device_id = g_device_id;
    g_device_id = new_device_id;
    if (!Sys_Param_Save()) {
      g_device_id = old_device_id;
      Protocol_SendError();
      return 1;
    }

    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SET_BAUDRATE) {
    if (frame.content_len != 1U || !Sys_Param_IsBaudCodeValid(frame.content[0])) {
      Protocol_SendError();
      return 1;
    }

    new_baud_code = frame.content[0];
    old_baud_code = g_baud_code;
    if (!Sys_Param_SetBaudCode(new_baud_code)) {
      Protocol_SendError();
      return 1;
    }
    if (!Sys_Param_Save()) {
      g_baud_code = old_baud_code;
      Protocol_SendError();
      return 1;
    }

    Protocol_SendOk(frame.cmd);
    RS485_WaitTxDone(1000U);
    delay_1ms(50);
    RS485_Init();
    return 1;
  }

  if (frame.cmd == CMD_REBOOT) {
    Protocol_SendOk(frame.cmd);
    delay_1ms(100);
    NVIC_SystemReset();
    return 1;
  }

  if (frame.cmd == CMD_SET_TIME) {
    if (frame.content_len != 4U) {
      Protocol_SendError();
      return 1;
    }
    timestamp = ReadU32BE(frame.content);
    g_protocol_time_shadow = timestamp;
    UnixToDateTime(timestamp, &year, &month, &day, &hour, &minute, &second);
    RTC_SetTime(DEC2BCD(year % 100U), DEC2BCD(month), DEC2BCD(day),
                DEC2BCD(hour), DEC2BCD(minute), DEC2BCD(second));
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_TIME) {
    rtc_current_time_get(&rtc_initpara);
    year = (uint16_t)(2000U + BcdToDec(rtc_initpara.year));
    month = BcdToDec(rtc_initpara.month);
    day = BcdToDec(rtc_initpara.date);
    hour = BcdToDec(rtc_initpara.hour);
    minute = BcdToDec(rtc_initpara.minute);
    second = BcdToDec(rtc_initpara.second);
    timestamp = DateTimeToUnix(year, month, day, hour, minute, second);
    Protocol_WriteU32BE(content, timestamp);
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_CH0) {
    Protocol_WriteFloatBE(content, Sys_Ch0_GetLatestValue() * g_ch0_ratio);
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_CH1) {
    Protocol_WriteFloatBE(content, Sys_Ch1_GetLatestValue() * g_ch1_ratio);
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_QUERY_EXT_ADC) {
    Protocol_WriteFloatBE(content, Sys_ExtAdc_GetTemperature());
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_SET_CH0_RATIO) {
    if (frame.content_len != 4U) {
      Protocol_SendError();
      return 1;
    }
    g_ch0_ratio = LimitRatio(ReadFloatBE(frame.content));
    if (!Sys_Param_Save()) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SET_CH1_RATIO) {
    if (frame.content_len != 4U) {
      Protocol_SendError();
      return 1;
    }
    g_ch1_ratio = LimitRatio(ReadFloatBE(frame.content));
    if (!Sys_Param_Save()) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SET_REPORT_INTERVAL) {
    if (frame.content_len != 1U || !Sys_Param_SetReportInterval(frame.content[0])) {
      Protocol_SendError();
      return 1;
    }
    if (!Sys_Param_Save()) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SET_DAC) {
    if (frame.content_len != 2U) {
      Protocol_SendError();
      return 1;
    }
    dac_value = ((uint16_t)frame.content[0] << 8) | frame.content[1];
    Sys_Dac_SetValue(dac_value);
    if (!Sys_Dac_SaveLastValue()) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SLEEP_WAKEUP) {
    if (frame.content_len != 0U) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    Sys_Sleep_Request();
    return 1;
  }

  if (frame.cmd == CMD_OTA_REQUEST) {
    if (frame.content_len != 0U) {
      Protocol_SendError();
      return 1;
    }
    Sys_StartupHeartbeat_Stop();
    Sys_AutoReport_Stop();
    Sys_Alarm_PrepareForOta();
    Protocol_SendOk(frame.cmd);
    RS485_WaitTxDone(1000U);
    RS485_SetDirection(RS485_RECV_MODE);
    delay_1ms(300);
    Protocol_SetOtaBootFlag();
    delay_1ms(20);
    NVIC_SystemReset();
    return 1;
  }

  if (frame.cmd == CMD_READ_ALL_THRESHOLD) {
    Protocol_WriteFloatBE(&content[0], g_ch0_threshold);
    Protocol_WriteFloatBE(&content[4], g_ch1_threshold);
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 8);
    return 1;
  }

  if (frame.cmd == CMD_READ_CH0_THRESHOLD) {
    Protocol_WriteFloatBE(content, g_ch0_threshold);
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_READ_CH1_THRESHOLD) {
    Protocol_WriteFloatBE(content, g_ch1_threshold);
    Protocol_SendFrame(FRAME_TYPE_ACK, frame.cmd, content, 4);
    return 1;
  }

  if (frame.cmd == CMD_SET_CH0_THRESHOLD) {
    if (frame.content_len != 4U) {
      Protocol_SendError();
      return 1;
    }
    param_value = ReadFloatBE(frame.content);
    g_ch0_threshold = param_value;
    if (!Sys_Param_Save()) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  if (frame.cmd == CMD_SET_CH1_THRESHOLD) {
    if (frame.content_len != 4U) {
      Protocol_SendError();
      return 1;
    }
    param_value = ReadFloatBE(frame.content);
    g_ch1_threshold = param_value;
    if (!Sys_Param_Save()) {
      Protocol_SendError();
      return 1;
    }
    Protocol_SendOk(frame.cmd);
    return 1;
  }

  Protocol_SendError();
  return 1;
}
