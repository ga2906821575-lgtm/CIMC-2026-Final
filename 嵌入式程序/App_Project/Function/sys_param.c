#include "sys_param.h"

#define APP_PARAM_RECORD_SIZE     ((uint32_t)sizeof(app_param_t))
#define APP_PARAM_SLOT_COUNT      (((APP_PARAM_FLASH_END - APP_PARAM_FLASH_ADDR + 1UL) / APP_PARAM_RECORD_SIZE))

uint16_t g_device_id = 0x0001U;
uint8_t g_baud_code = 0x13U;
uint8_t g_report_interval_code = 0x03U;
uint32_t g_report_interval_ms = 5000U;
float g_ch0_ratio = 1.0f;
float g_ch1_ratio = 1.0f;
float g_ch0_threshold = 10.0f;
float g_ch1_threshold = 10.0f;

static uint32_t g_param_sequence = 0;

static uint32_t Sys_Param_Crc32(const uint8_t *data, uint32_t len)
{
  uint32_t crc = 0xFFFFFFFFUL;
  uint32_t i;
  uint8_t bit;

  for (i = 0; i < len; i++) {
    crc ^= data[i];
    for (bit = 0; bit < 8U; bit++) {
      if (crc & 1UL) {
        crc = (crc >> 1) ^ 0xEDB88320UL;
      } else {
        crc >>= 1;
      }
    }
  }

  return ~crc;
}

static uint8_t Sys_Param_IsBlank(const app_param_t *param)
{
  const uint32_t *word = (const uint32_t *)param;
  uint32_t i;

  for (i = 0; i < (APP_PARAM_RECORD_SIZE / 4UL); i++) {
    if (word[i] != 0xFFFFFFFFUL) {
      return 0;
    }
  }

  return 1;
}

static uint8_t Sys_Param_IsRatioValid(float value)
{
  if (value != value) {
    return 0;
  }
  return (value >= 0.01f && value <= 100.0f);
}

uint8_t Sys_Param_IsBaudCodeValid(uint8_t code)
{
  return (code >= 0x11U && code <= 0x14U);
}

uint32_t Sys_Param_BaudCodeToValue(uint8_t code)
{
  switch (code) {
  case 0x11U:
    return 4800U;
  case 0x12U:
    return 9600U;
  case 0x14U:
    return 115200U;
  case 0x13U:
  default:
    return 19200U;
  }
}

uint8_t Sys_Param_SetBaudCode(uint8_t code)
{
  if (!Sys_Param_IsBaudCodeValid(code)) {
    return 0;
  }

  g_baud_code = code;
  return 1;
}

static uint8_t Sys_Param_IsValid(const app_param_t *param)
{
  uint32_t crc;

  if (param->magic != APP_PARAM_MAGIC) {
    return 0;
  }
  if (param->device_id == 0U || param->device_id == 0xFFFFU) {
    return 0;
  }
  if (!Sys_Param_IsBaudCodeValid(param->baud_code)) {
    return 0;
  }
  if (param->report_interval_code < 0x01U || param->report_interval_code > 0x03U) {
    return 0;
  }
  if (!Sys_Param_IsRatioValid(param->ch0_ratio) ||
      !Sys_Param_IsRatioValid(param->ch1_ratio)) {
    return 0;
  }

  crc = Sys_Param_Crc32((const uint8_t *)param, APP_PARAM_RECORD_SIZE - 4UL);
  return (crc == param->crc32);
}

uint8_t Sys_Param_SetReportInterval(uint8_t code)
{
  if (code == 0x01U) {
    g_report_interval_code = code;
    g_report_interval_ms = 1000U;
    return 1;
  }
  if (code == 0x02U) {
    g_report_interval_code = code;
    g_report_interval_ms = 3000U;
    return 1;
  }
  if (code == 0x03U) {
    g_report_interval_code = code;
    g_report_interval_ms = 5000U;
    return 1;
  }
  return 0;
}

void Sys_Param_LoadDefault(void)
{
  g_device_id = 0x0001U;
  g_baud_code = 0x13U;
  Sys_Param_SetReportInterval(0x03U);
  g_ch0_ratio = 1.0f;
  g_ch1_ratio = 1.0f;
  g_ch0_threshold = 10.0f;
  g_ch1_threshold = 10.0f;
  g_param_sequence = 0;
}

static void Sys_Param_Apply(const app_param_t *param)
{
  g_device_id = param->device_id;
  g_baud_code = param->baud_code;
  Sys_Param_SetReportInterval(param->report_interval_code);
  g_ch0_ratio = param->ch0_ratio;
  g_ch1_ratio = param->ch1_ratio;
  g_ch0_threshold = param->ch0_threshold;
  g_ch1_threshold = param->ch1_threshold;
  g_param_sequence = param->sequence;
}

uint8_t Sys_Param_Load(void)
{
  uint32_t i;
  const app_param_t *param;
  const app_param_t *latest = 0;

  for (i = 0; i < APP_PARAM_SLOT_COUNT; i++) {
    param = (const app_param_t *)(APP_PARAM_FLASH_ADDR + i * APP_PARAM_RECORD_SIZE);
    if (Sys_Param_IsBlank(param)) {
      break;
    }
    if (Sys_Param_IsValid(param)) {
      if (latest == 0 || param->sequence >= latest->sequence) {
        latest = param;
      }
    }
  }

  if (latest == 0) {
    return 0;
  }

  Sys_Param_Apply(latest);
  return 1;
}

static uint8_t Sys_Param_BuildRecord(app_param_t *param)
{
  param->magic = APP_PARAM_MAGIC;
  param->sequence = g_param_sequence + 1UL;
  param->device_id = g_device_id;
  param->baud_code = g_baud_code;
  param->report_interval_code = g_report_interval_code;
  param->ch0_ratio = g_ch0_ratio;
  param->ch1_ratio = g_ch1_ratio;
  param->ch0_threshold = g_ch0_threshold;
  param->ch1_threshold = g_ch1_threshold;
  param->crc32 = Sys_Param_Crc32((const uint8_t *)param, APP_PARAM_RECORD_SIZE - 4UL);
  return 1;
}

uint8_t Sys_Param_Save(void)
{
  app_param_t param;
  app_param_t *slot;
  uint32_t i;
  uint32_t j;
  const uint32_t *src;
  uint32_t addr;
  uint8_t ok = 1;

  for (i = 0; i < APP_PARAM_SLOT_COUNT; i++) {
    slot = (app_param_t *)(APP_PARAM_FLASH_ADDR + i * APP_PARAM_RECORD_SIZE);
    if (Sys_Param_IsBlank(slot)) {
      break;
    }
  }

  if (i >= APP_PARAM_SLOT_COUNT) {
    return 0;
  }

  Sys_Param_BuildRecord(&param);
  src = (const uint32_t *)&param;
  addr = APP_PARAM_FLASH_ADDR + i * APP_PARAM_RECORD_SIZE;

  fmc_unlock();
  fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR |
                 FMC_FLAG_PGMERR | FMC_FLAG_PGSERR | FMC_FLAG_RDDERR);

  for (j = 0; j < (APP_PARAM_RECORD_SIZE / 4UL); j++) {
    if (fmc_word_program(addr + j * 4UL, src[j]) != FMC_READY) {
      ok = 0;
      break;
    }
  }

  fmc_lock();

  if (!ok) {
    return 0;
  }

  slot = (app_param_t *)addr;
  if (!Sys_Param_IsValid(slot)) {
    return 0;
  }

  g_param_sequence = param.sequence;
  return 1;
}

void Sys_Param_Init(void)
{
  if (!Sys_Param_Load()) {
    Sys_Param_LoadDefault();
    (void)Sys_Param_Save();
  }
}
