/************************************************************
 * 文件：Function.c
 * 平台：CIMC IHD V1.0
 * 说明：Bootloader 最小启动流程
 ************************************************************/

#include "Function.h"
#include "LED.h"
#include "OLED.h"
#include "usart.h"

#define APP_START_ADDR  0x08011000U
#define APP_END_ADDR    0x08030FFFU
#define SRAM_START_ADDR 0x20000000U
#define SRAM_END_ADDR   0x20030000U
#define APP_PARAM_FLASH_ADDR 0x08010000U
#define APP_PARAM_FLASH_END  0x08010FFFU
#define APP_PARAM_MAGIC      0x2026C1A5U
#define OTA_BOOT_FLAG_MAGIC  0x20260501U
#define FW_TEMP_START_ADDR   0x08051000U
#define FW_TEMP_END_ADDR     0x08070FFFU
#define FW_TEMP_MAX_SIZE     (FW_TEMP_END_ADDR - FW_TEMP_START_ADDR + 1U)
#define APP_AREA_SIZE        (APP_END_ADDR - APP_START_ADDR + 1U)
#define FW_MAGIC_WORD        0x5AA5C33CU
#define CMD_OTA_PREPARE      0x0502U
#define CMD_OTA_EXECUTE      0x0503U
#define PROTOCOL_VERSION     0x02U
#define PROTOCOL_BROADCAST_ID 0xFFFFU
#define FW_VECTOR_SRAM_END   0x2007FFFFU
#define BOOT_OTA_DEBUG_OUTPUT 0
#define OTA_DEBUG_MAGIC      0x20260503U
#define OTA_VERIFY_OK        0x00000001U

typedef void (*pFunction)(void);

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
} boot_app_param_t;

static uint16_t g_boot_device_id = 0x0001U;
static uint8_t g_boot_baud_code = 0x13U;
static uint32_t g_boot_baudrate = 19200U;
static uint8_t g_boot_ota_requested = 0U;
static uint8_t g_boot_oled_ready = 0U;
static volatile uint8_t g_fw_rx_active = 0U;
static volatile uint32_t g_fw_rx_size = 0U;
static volatile uint16_t g_fw_rx_idle_ms = 0U;
static volatile uint8_t g_fw_magic_ok = 0U;
static volatile uint8_t g_fw_ready = 0U;

static void OLED_ShowStatus(const char *status)
{
    if (!g_boot_oled_ready) {
        return;
    }

    OLED_Clear();
    OLED_ShowString(0, 0, (uint8_t *)"2026827482", 16);
    OLED_ShowString(0, 16, (uint8_t *)status, 16);
    OLED_Refresh();
}

static uint32_t Boot_Crc32(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t i;
    uint8_t bit;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (bit = 0; bit < 8U; bit++) {
            if (crc & 1U) {
                crc = (crc >> 1) ^ 0xEDB88320U;
            } else {
                crc >>= 1;
            }
        }
    }

    return ~crc;
}

static uint8_t Boot_IsBaudCodeValid(uint8_t code)
{
    return (code >= 0x11U && code <= 0x14U);
}

static uint32_t Boot_BaudCodeToValue(uint8_t code)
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

static uint8_t Boot_ParamIsBlank(const boot_app_param_t *param)
{
    const uint32_t *word = (const uint32_t *)param;
    uint32_t i;

    for (i = 0; i < (sizeof(boot_app_param_t) / 4U); i++) {
        if (word[i] != 0xFFFFFFFFU) {
            return 0;
        }
    }

    return 1;
}

static uint8_t Boot_ParamIsValid(const boot_app_param_t *param)
{
    uint32_t crc;

    if (param->magic != APP_PARAM_MAGIC) {
        return 0;
    }
    if (param->device_id == 0U || param->device_id == 0xFFFFU) {
        return 0;
    }
    if (!Boot_IsBaudCodeValid(param->baud_code)) {
        return 0;
    }

    crc = Boot_Crc32((const uint8_t *)param, sizeof(boot_app_param_t) - 4U);
    return (crc == param->crc32);
}

static void Boot_LoadParam(void)
{
    const boot_app_param_t *param;
    const boot_app_param_t *latest = 0;
    uint32_t addr;

    for (addr = APP_PARAM_FLASH_ADDR; addr <= APP_PARAM_FLASH_END; addr += sizeof(boot_app_param_t)) {
        param = (const boot_app_param_t *)addr;
        if (Boot_ParamIsBlank(param)) {
            break;
        }
        if (Boot_ParamIsValid(param)) {
            if (latest == 0 || param->sequence >= latest->sequence) {
                latest = param;
            }
        }
    }

    if (latest != 0) {
        g_boot_device_id = latest->device_id;
        g_boot_baud_code = latest->baud_code;
    }

    g_boot_baudrate = Boot_BaudCodeToValue(g_boot_baud_code);
}

static uint8_t Boot_IsOtaRequested(void)
{
    return ((RTC_BKP0 == OTA_BOOT_FLAG_MAGIC) || (RTC_BKP7 == OTA_BOOT_FLAG_MAGIC));
}

static void Boot_ClearOtaRequest(void)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();
    RTC_BKP0 = 0U;
    RTC_BKP7 = 0U;
}

#if BOOT_OTA_DEBUG_OUTPUT
static void Boot_SaveUpgradeDebugInfo(uint32_t fw_size, uint32_t header_skip, uint32_t verify)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();
    RTC_BKP1 = OTA_DEBUG_MAGIC;
    RTC_BKP2 = fw_size;
    RTC_BKP3 = header_skip;
    RTC_BKP4 = verify;
}

static void Boot_ClearUpgradeDebugInfo(void)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();
    RTC_BKP1 = 0U;
    RTC_BKP2 = 0U;
    RTC_BKP3 = 0U;
    RTC_BKP4 = 0U;
}
#endif

static void Boot_SendText(const char *text)
{
    RS485_SendBytes((uint8_t *)text, (uint16_t)strlen(text));
    (void)RS485_WaitTxDone(1000U);
}

static void Boot_SendOtaInitPrompt(void)
{
    Boot_SendText("using command to interrupt start Application\r\n");
    Boot_SendText("wait for start Application(10s)......\r\n");
}

#if BOOT_OTA_DEBUG_OUTPUT
static void Boot_SendAppDebugInfo(uint32_t app_msp, uint32_t app_reset, uint8_t valid)
{
    char line[64];

    snprintf(line, sizeof(line), "APP MSP=0x%08lX\r\n", (unsigned long)app_msp);
    Boot_SendText(line);
    snprintf(line, sizeof(line), "APP RESET=0x%08lX\r\n", (unsigned long)app_reset);
    Boot_SendText(line);
    snprintf(line, sizeof(line), "APP VALID=%u\r\n", valid);
    Boot_SendText(line);
}

static void Boot_SendUpgradeDebugInfo(void)
{
    char line[64];

    if (RTC_BKP1 != OTA_DEBUG_MAGIC) {
        return;
    }

    snprintf(line, sizeof(line), "FW_SIZE=%lu\r\n", (unsigned long)RTC_BKP2);
    Boot_SendText(line);
    snprintf(line, sizeof(line), "HEADER_SKIP=%lu\r\n", (unsigned long)RTC_BKP3);
    Boot_SendText(line);
    snprintf(line, sizeof(line), "VERIFY=%s\r\n", (RTC_BKP4 == OTA_VERIFY_OK) ? "OK" : "ERR");
    Boot_SendText(line);

    Boot_ClearUpgradeDebugInfo();
}
#endif

static uint8_t Boot_HexToNibble(uint8_t ch, uint8_t *value)
{
    if (ch >= '0' && ch <= '9') {
        *value = ch - '0';
        return 1;
    }
    if (ch >= 'A' && ch <= 'F') {
        *value = ch - 'A' + 10U;
        return 1;
    }
    if (ch >= 'a' && ch <= 'f') {
        *value = ch - 'a' + 10U;
        return 1;
    }
    return 0;
}

static uint8_t Boot_NibbleToHex(uint8_t value)
{
    value &= 0x0FU;
    if (value < 10U) {
        return '0' + value;
    }
    return 'A' + value - 10U;
}

static uint16_t Boot_Crc16Modbus(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFFU;
    uint16_t i;
    uint8_t bit;

    for (i = 0; i < len; i++) {
        crc ^= buf[i];
        for (bit = 0; bit < 8U; bit++) {
            if (crc & 0x0001U) {
                crc = (crc >> 1) ^ 0xA001U;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}

static uint16_t Boot_BuildAsciiFrame(uint8_t frame_type, uint16_t cmd,
                                     const uint8_t *content, uint8_t content_len,
                                     uint8_t *ascii_out, uint16_t ascii_max)
{
    uint8_t bytes[32];
    uint16_t byte_len;
    uint16_t crc;
    uint16_t i;
    uint16_t pos = 0U;

    byte_len = (uint16_t)(13U + content_len);
    if (ascii_max < (uint16_t)(byte_len * 2U) || content_len > 8U) {
        return 0U;
    }

    bytes[0] = 0xA5U;
    bytes[1] = 0xB6U;
    bytes[2] = (uint8_t)(g_boot_device_id >> 8);
    bytes[3] = (uint8_t)g_boot_device_id;
    bytes[4] = frame_type;
    bytes[5] = (uint8_t)(cmd >> 8);
    bytes[6] = (uint8_t)cmd;
    bytes[7] = content_len;
    bytes[8] = PROTOCOL_VERSION;

    for (i = 0; i < content_len; i++) {
        bytes[9U + i] = content[i];
    }

    crc = Boot_Crc16Modbus(bytes, (uint16_t)(9U + content_len));
    bytes[9U + content_len] = (uint8_t)(crc >> 8);
    bytes[10U + content_len] = (uint8_t)crc;
    bytes[11U + content_len] = 0xB6U;
    bytes[12U + content_len] = 0xA5U;

    for (i = 0; i < byte_len; i++) {
        ascii_out[pos++] = Boot_NibbleToHex(bytes[i] >> 4);
        ascii_out[pos++] = Boot_NibbleToHex(bytes[i]);
    }

    return pos;
}

static void Boot_SendProtocolOk(uint16_t cmd)
{
    uint8_t content[1] = {0xFFU};
    uint8_t ascii_buf[64];
    uint16_t ascii_len;

    ascii_len = Boot_BuildAsciiFrame(0x02U, cmd, content, 1U, ascii_buf, sizeof(ascii_buf));
    if (ascii_len > 0U) {
        RS485_SendBytes(ascii_buf, ascii_len);
        (void)RS485_WaitTxDone(1000U);
    }
}

static void Boot_SendProtocolError(uint16_t cmd)
{
    uint8_t ascii_buf[64];
    uint16_t ascii_len;

    ascii_len = Boot_BuildAsciiFrame(0xFFU, cmd, 0, 0U, ascii_buf, sizeof(ascii_buf));
    if (ascii_len > 0U) {
        RS485_SendBytes(ascii_buf, ascii_len);
        (void)RS485_WaitTxDone(1000U);
    }
}

static uint8_t Boot_ParseOtaCommandId(const uint8_t *ascii, uint16_t ascii_len,
                                      uint16_t *parsed_cmd)
{
    uint8_t bytes[16];
    uint16_t i;
    uint8_t hi;
    uint8_t lo;
    uint16_t target_id;
    uint16_t recv_crc;
    uint16_t calc_crc;

    while (ascii_len > 0U &&
           (ascii[ascii_len - 1U] == '\r' || ascii[ascii_len - 1U] == '\n')) {
        ascii_len--;
    }

    if (ascii_len != 26U) {
        return 0U;
    }

    for (i = 0; i < 13U; i++) {
        if (!Boot_HexToNibble(ascii[i * 2U], &hi) ||
            !Boot_HexToNibble(ascii[i * 2U + 1U], &lo)) {
            return 0U;
        }
        bytes[i] = (uint8_t)((hi << 4) | lo);
    }

    if (bytes[0] != 0xA5U || bytes[1] != 0xB6U ||
        bytes[11] != 0xB6U || bytes[12] != 0xA5U) {
        return 0U;
    }

    target_id = ((uint16_t)bytes[2] << 8) | bytes[3];
    if (target_id != g_boot_device_id && target_id != PROTOCOL_BROADCAST_ID) {
        return 0U;
    }

    if (bytes[4] != 0x01U || bytes[7] != 0U || bytes[8] != PROTOCOL_VERSION) {
        return 0U;
    }

    recv_crc = ((uint16_t)bytes[9] << 8) | bytes[10];
    calc_crc = Boot_Crc16Modbus(bytes, 9U);
    if (recv_crc != calc_crc) {
        return 0U;
    }

    *parsed_cmd = ((uint16_t)bytes[5] << 8) | bytes[6];
    return 1U;
}

static void Boot_FlashClearFlags(void)
{
    fmc_flag_clear(FMC_FLAG_END | FMC_FLAG_OPERR | FMC_FLAG_WPERR |
                   FMC_FLAG_PGMERR | FMC_FLAG_PGSERR | FMC_FLAG_RDDERR);
}

static uint8_t Boot_EraseFirmwareTemp(void)
{
    uint32_t addr;
    fmc_state_enum state;

    fmc_unlock();
    Boot_FlashClearFlags();

    for (addr = FW_TEMP_START_ADDR; addr <= FW_TEMP_END_ADDR; addr += 0x1000U) {
        state = fmc_page_erase(addr);
        if (state != FMC_READY) {
            fmc_lock();
            return 0U;
        }
    }

    Boot_FlashClearFlags();
    fmc_lock();
    return 1U;
}

static uint8_t Boot_WriteFirmwareBytes(uint32_t offset, const uint8_t *data, uint16_t len)
{
    uint16_t i;
    uint32_t addr;

    if ((offset + len) > FW_TEMP_MAX_SIZE) {
        return 0U;
    }

    fmc_unlock();
    Boot_FlashClearFlags();

    for (i = 0; i < len; i++) {
        addr = FW_TEMP_START_ADDR + offset + i;
        if (fmc_byte_program(addr, data[i]) != FMC_READY) {
            fmc_lock();
            return 0U;
        }
        if (*(volatile uint8_t *)addr != data[i]) {
            fmc_lock();
            return 0U;
        }
    }

    Boot_FlashClearFlags();
    fmc_lock();
    return 1U;
}

static void Boot_ResetFirmwareState(void)
{
    g_fw_rx_active = 0U;
    g_fw_rx_size = 0U;
    g_fw_rx_idle_ms = 0U;
    g_fw_magic_ok = 0U;
    g_fw_ready = 0U;
    RS485_ClearRxState();
}

static uint32_t Boot_ReadMagicWord(void)
{
    return ((uint32_t)(*(volatile uint8_t *)(FW_TEMP_START_ADDR)) << 24) |
           ((uint32_t)(*(volatile uint8_t *)(FW_TEMP_START_ADDR + 1U)) << 16) |
           ((uint32_t)(*(volatile uint8_t *)(FW_TEMP_START_ADDR + 2U)) << 8) |
           ((uint32_t)(*(volatile uint8_t *)(FW_TEMP_START_ADDR + 3U)));
}

static uint8_t Boot_IsValidAppVector(uint32_t addr)
{
    uint32_t app_msp = *(volatile uint32_t *)addr;
    uint32_t app_reset = *(volatile uint32_t *)(addr + 4U);
    uint32_t reset_addr = app_reset & 0xFFFFFFFEU;

    if (app_msp < SRAM_START_ADDR || app_msp > FW_VECTOR_SRAM_END) {
        return 0U;
    }

    if (reset_addr < APP_START_ADDR || reset_addr > APP_END_ADDR) {
        return 0U;
    }

    return 1U;
}

static uint8_t Boot_FindFirmwareImageOffset(uint32_t *image_offset)
{
    if (g_fw_rx_size <= 4U || Boot_ReadMagicWord() != FW_MAGIC_WORD) {
        return 0U;
    }

    if (g_fw_rx_size >= 12U && Boot_IsValidAppVector(FW_TEMP_START_ADDR + 4U)) {
        *image_offset = 4U;
        return 1U;
    }

    if (g_fw_rx_size >= 16U && Boot_IsValidAppVector(FW_TEMP_START_ADDR + 8U)) {
        *image_offset = 8U;
        return 1U;
    }

    return 0U;
}

static uint8_t Boot_EraseAppArea(void)
{
    uint32_t addr;
    fmc_state_enum state;

    fmc_unlock();
    Boot_FlashClearFlags();

    for (addr = APP_START_ADDR; addr <= APP_END_ADDR; addr += 0x1000U) {
        state = fmc_page_erase(addr);
        if (state != FMC_READY) {
            fmc_lock();
            return 0U;
        }
    }

    Boot_FlashClearFlags();
    fmc_lock();
    return 1U;
}

static uint8_t Boot_CopyTempToApp(uint32_t image_offset, uint32_t image_size)
{
    uint32_t i;
    uint32_t src_addr;
    uint32_t dst_addr;
    uint32_t word;

    if (image_size == 0U || image_size > APP_AREA_SIZE) {
        return 0U;
    }
    if ((image_offset + image_size) > FW_TEMP_MAX_SIZE) {
        return 0U;
    }

    fmc_unlock();
    Boot_FlashClearFlags();

    for (i = 0U; (i + 4U) <= image_size; i += 4U) {
        src_addr = FW_TEMP_START_ADDR + image_offset + i;
        dst_addr = APP_START_ADDR + i;
        word = *(volatile uint32_t *)src_addr;
        if (fmc_word_program(dst_addr, word) != FMC_READY) {
            fmc_lock();
            return 0U;
        }
        if (*(volatile uint32_t *)dst_addr != word) {
            fmc_lock();
            return 0U;
        }
    }

    for (; i < image_size; i++) {
        src_addr = FW_TEMP_START_ADDR + image_offset + i;
        dst_addr = APP_START_ADDR + i;
        if (fmc_byte_program(dst_addr, *(volatile uint8_t *)src_addr) != FMC_READY) {
            fmc_lock();
            return 0U;
        }
        if (*(volatile uint8_t *)dst_addr != *(volatile uint8_t *)src_addr) {
            fmc_lock();
            return 0U;
        }
    }

    Boot_FlashClearFlags();
    fmc_lock();
    return 1U;
}

static uint8_t Boot_VerifyAppImage(uint32_t image_offset, uint32_t image_size)
{
    uint32_t i;

    if (image_size == 0U || image_size > APP_AREA_SIZE) {
        return 0U;
    }

    for (i = 0U; i < image_size; i++) {
        if (*(volatile uint8_t *)(APP_START_ADDR + i) !=
            *(volatile uint8_t *)(FW_TEMP_START_ADDR + image_offset + i)) {
            return 0U;
        }
    }

    return Boot_IsValidAppVector(APP_START_ADDR);
}

static void Boot_HandleOtaExecute(void)
{
    uint32_t image_offset = 0U;
    uint32_t image_size;

    if (g_fw_ready != 1U || g_fw_magic_ok != 1U) {
        Boot_SendProtocolError(CMD_OTA_EXECUTE);
        OLED_ShowStatus("Bootloader");
        return;
    }

    if (!Boot_FindFirmwareImageOffset(&image_offset)) {
        Boot_SendProtocolError(CMD_OTA_EXECUTE);
        OLED_ShowStatus("Bootloader");
        return;
    }

    if (g_fw_rx_size <= image_offset) {
        Boot_SendProtocolError(CMD_OTA_EXECUTE);
        OLED_ShowStatus("Bootloader");
        return;
    }

    image_size = g_fw_rx_size - image_offset;
    if (image_size == 0U || image_size > APP_AREA_SIZE) {
        Boot_SendProtocolError(CMD_OTA_EXECUTE);
        OLED_ShowStatus("Bootloader");
        return;
    }

    Boot_SendProtocolOk(CMD_OTA_EXECUTE);
    delay_1ms(50);

    OLED_ShowStatus("UPG APP");

    if (!Boot_EraseAppArea()) {
        OLED_ShowStatus("UPG ERR");
        return;
    }

    if (!Boot_CopyTempToApp(image_offset, image_size)) {
        OLED_ShowStatus("UPG ERR");
        return;
    }

    if (!Boot_VerifyAppImage(image_offset, image_size)) {
        OLED_ShowStatus("UPG ERR");
        return;
    }

#if BOOT_OTA_DEBUG_OUTPUT
    Boot_SaveUpgradeDebugInfo(g_fw_rx_size, image_offset, OTA_VERIFY_OK);
#endif
    OLED_ShowStatus("UPG OK");
    delay_1ms(200);
    NVIC_SystemReset();
}

static void Boot_FirmwareReceiveFinish(void)
{
    uint32_t magic;

    g_fw_rx_active = 0U;
    g_fw_magic_ok = 0U;
    g_fw_ready = 0U;

    if (g_fw_rx_size < 4U) {
        Boot_SendProtocolError(CMD_OTA_PREPARE);
        Boot_ResetFirmwareState();
        OLED_ShowStatus("Bootloader");
        return;
    }

    magic = Boot_ReadMagicWord();

    if (magic == FW_MAGIC_WORD) {
        g_fw_magic_ok = 1U;
        g_fw_ready = 1U;
        Boot_SendProtocolOk(CMD_OTA_PREPARE);
    } else {
        Boot_SendProtocolError(CMD_OTA_PREPARE);
        Boot_ResetFirmwareState();
    }

    OLED_ShowStatus("Bootloader");
}

static void Boot_ReceiveFirmwareBin(void)
{
    uint8_t buf[RS485_RECV_BUF_SIZE];
    uint16_t len;
    uint16_t raw_count = 0U;
    uint16_t last_raw_count = 0U;

    Boot_ResetFirmwareState();
    g_fw_rx_active = 1U;

    if (!Boot_EraseFirmwareTemp()) {
        Boot_SendProtocolError(CMD_OTA_PREPARE);
        Boot_ResetFirmwareState();
        OLED_ShowStatus("Bootloader");
        return;
    }

    OLED_ShowStatus("RX BIN");

    while (g_fw_rx_active) {
        if (RS485_HasRxError()) {
            Boot_SendProtocolError(CMD_OTA_PREPARE);
            Boot_ResetFirmwareState();
            OLED_ShowStatus("Bootloader");
            return;
        }

        if (RS485_HasFrame()) {
            len = RS485_GetFrame(buf, sizeof(buf));
            if (len > 0U) {
                if (!Boot_WriteFirmwareBytes(g_fw_rx_size, buf, len)) {
                    Boot_SendProtocolError(CMD_OTA_PREPARE);
                    Boot_ResetFirmwareState();
                    OLED_ShowStatus("Bootloader");
                    return;
                }
                g_fw_rx_size += len;
                g_fw_rx_idle_ms = 0U;
                last_raw_count = RS485_GetRawCount();
            }
        } else {
            delay_1ms(1);
            raw_count = RS485_GetRawCount();
            if (raw_count != last_raw_count) {
                last_raw_count = raw_count;
                g_fw_rx_idle_ms = 0U;
            } else {
                g_fw_rx_idle_ms++;
            }

            if (raw_count > 0U && g_fw_rx_idle_ms >= 30U) {
                RS485_FlushRawData();
                g_fw_rx_idle_ms = 0U;
                last_raw_count = 0U;
            } else if (g_fw_rx_size > 0U && raw_count == 0U && g_fw_rx_idle_ms >= 1000U) {
                Boot_FirmwareReceiveFinish();
                return;
            }
            if (g_fw_rx_size == 0U && raw_count == 0U && g_fw_rx_idle_ms >= 5000U) {
                Boot_SendProtocolError(CMD_OTA_PREPARE);
                Boot_ResetFirmwareState();
                OLED_ShowStatus("Bootloader");
                return;
            }
        }
    }
}

static uint8_t Boot_CheckOtaCommand(void)
{
    uint8_t frame_buf[RS485_RECV_BUF_SIZE];
    uint16_t frame_len;
    uint16_t cmd;

    if (!RS485_HasFrame()) {
        return 0U;
    }

    frame_len = RS485_GetFrame(frame_buf, sizeof(frame_buf));
    if (!Boot_ParseOtaCommandId(frame_buf, frame_len, &cmd)) {
        return 0U;
    }

    if (cmd == CMD_OTA_PREPARE) {
        OLED_ShowStatus("OTA CMD");
        Boot_ReceiveFirmwareBin();
        return 1U;
    }

    if (cmd == CMD_OTA_EXECUTE) {
        OLED_ShowStatus("OTA CMD");
        Boot_HandleOtaExecute();
        return 1U;
    }

    return 0U;
}

static uint8_t Boot_WaitOtaPrepareWindow(void)
{
    uint16_t elapsed_ms;

    for (elapsed_ms = 0U; elapsed_ms < 10000U; elapsed_ms++) {
        if (Boot_CheckOtaCommand()) {
            return 1U;
        }

        delay_1ms(1);

        if (elapsed_ms == 2999U) {
            Boot_SendText("wait for start Application(7s)......\r\n");
        } else if (elapsed_ms == 5999U) {
            Boot_SendText("wait for start Application(4s)......\r\n");
        } else if (elapsed_ms == 8999U) {
            Boot_SendText("wait for start Application(1s)......\r\n");
        }
    }

    return 0U;
}

static uint8_t App_IsValid(uint32_t app_addr, uint32_t *app_msp, uint32_t *app_reset)
{
    uint32_t reset_addr;

    *app_msp = *(__IO uint32_t *)app_addr;
    *app_reset = *(__IO uint32_t *)(app_addr + 4U);
    reset_addr = *app_reset & 0xFFFFFFFEU;

    if ((*app_msp < SRAM_START_ADDR) || (*app_msp > SRAM_END_ADDR)) {
        OLED_ShowStatus("MSP BAD");
        return 0;
    }

    if ((reset_addr < APP_START_ADDR) || (reset_addr > APP_END_ADDR)) {
        OLED_ShowStatus("RST BAD");
        return 0;
    }

    return 1;
}

static void Jump_ToApp(uint32_t app_addr)
{
    pFunction jump_to_app;

    RS485_DeInitForJump();

    __disable_irq();

    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;

    for (uint32_t i = 0; i < 8; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }
    NVIC_ClearPendingIRQ(USART1_IRQn);

    SCB->VTOR = app_addr;
    __DSB();
    __ISB();

    __set_MSP(*(__IO uint32_t *)app_addr);

    jump_to_app = (pFunction)(*(__IO uint32_t *)(app_addr + 4U));
    jump_to_app();
}

void System_Init(void)
{
    systick_config();
    LED_Init();
    g_boot_ota_requested = Boot_IsOtaRequested();

    if (!g_boot_ota_requested) {
        OLED_Init();
        g_boot_oled_ready = 1U;
        OLED_ShowStatus("BL START");
    }

    Boot_LoadParam();

    if (!g_boot_ota_requested) {
        OLED_ShowStatus("LOAD PARAM");
    }

    (void)g_boot_device_id;
    RS485_InitWithBaud(g_boot_baudrate);
}

void UsrFunction(void)
{
    uint32_t app_msp = 0U;
    uint32_t app_reset = 0U;
    uint8_t ota_requested;
    uint8_t app_valid;

    ota_requested = g_boot_ota_requested;

    if (ota_requested) {
        Boot_SendOtaInitPrompt();
        Boot_ClearOtaRequest();

        if (Boot_WaitOtaPrepareWindow()) {
            while (1) {
                (void)Boot_CheckOtaCommand();
                delay_1ms(10);
            }
        }

        OLED_ShowStatus("Check App");
        delay_1ms(300);

        if (App_IsValid(APP_START_ADDR, &app_msp, &app_reset)) {
            OLED_ShowStatus("Jump App");
            delay_1ms(300);
            Jump_ToApp(APP_START_ADDR);
        }
    }

    OLED_ShowStatus("Bootloader");

    LED1_ON();
    delay_1ms(100);
    LED1_OFF();

    OLED_ShowStatus("NO FLAG");
    delay_1ms(300);
    OLED_ShowStatus("NORMAL WAIT");
    for (uint8_t i = 0; i < 5U; i++) {
        LED1_ON();
        delay_1ms(100);
        LED1_OFF();
        delay_1ms(900);
    }

    OLED_ShowStatus("Check App");
    delay_1ms(300);

    app_valid = App_IsValid(APP_START_ADDR, &app_msp, &app_reset);
#if BOOT_OTA_DEBUG_OUTPUT
    Boot_SendUpgradeDebugInfo();
    Boot_SendAppDebugInfo(app_msp, app_reset, app_valid);
#endif

    if (app_valid) {
        LED2_ON();
        delay_1ms(100);
        LED2_OFF();
        delay_1ms(100);
        LED2_ON();
        delay_1ms(100);
        LED2_OFF();

        OLED_ShowStatus("Jump App");
        delay_1ms(300);
        Jump_ToApp(APP_START_ADDR);
    }

    while (1) {
        LED3_ON();
        delay_1ms(500);
        LED3_OFF();
        delay_1ms(500);
    }
}
