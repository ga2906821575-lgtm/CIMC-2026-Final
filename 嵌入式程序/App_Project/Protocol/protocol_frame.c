#include "protocol_frame.h"
#include "protocol_crc16.h"

extern uint16_t g_device_id;

static uint8_t HexToNibble(uint8_t ch, uint8_t *value)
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

static uint8_t NibbleToHex(uint8_t value)
{
  value &= 0x0FU;
  if (value < 10U) {
    return '0' + value;
  }
  return 'A' + value - 10U;
}

static uint8_t HasAsciiHead(const uint8_t *ascii, uint16_t ascii_len)
{
  return (ascii_len >= 4U &&
          ascii[0] == 'A' && ascii[1] == '5' &&
          ascii[2] == 'B' && ascii[3] == '6');
}

static uint8_t HasAsciiTail(const uint8_t *ascii, uint16_t ascii_len)
{
  return (ascii_len >= 4U &&
          ascii[ascii_len - 4U] == 'B' && ascii[ascii_len - 3U] == '6' &&
          ascii[ascii_len - 2U] == 'A' && ascii[ascii_len - 1U] == '5');
}

static uint8_t ReadAsciiTargetId(const uint8_t *ascii, uint16_t ascii_len, uint16_t *target_id)
{
  uint8_t n0;
  uint8_t n1;
  uint8_t n2;
  uint8_t n3;

  if (ascii_len < 8U || target_id == 0) {
    return 0;
  }

  if (!HexToNibble(ascii[4], &n0) ||
      !HexToNibble(ascii[5], &n1) ||
      !HexToNibble(ascii[6], &n2) ||
      !HexToNibble(ascii[7], &n3)) {
    return 0;
  }

  *target_id = (uint16_t)((uint16_t)n0 << 12) |
               (uint16_t)((uint16_t)n1 << 8) |
               (uint16_t)((uint16_t)n2 << 4) |
               (uint16_t)n3;
  return 1;
}

uint8_t Protocol_IsMaybeAsciiFrame(const uint8_t *ascii, uint16_t ascii_len)
{
  if (ascii == 0 || ascii_len < 4U) {
    return 0;
  }

  return (HasAsciiHead(ascii, ascii_len) || HasAsciiTail(ascii, ascii_len));
}

protocol_parse_result_t Protocol_ParseAsciiFrame(const uint8_t *ascii, uint16_t ascii_len,
                                                 protocol_frame_t *frame)
{
  uint8_t bytes[160];
  uint16_t byte_len;
  uint16_t i;
  uint8_t hi;
  uint8_t lo;
  uint8_t content_len;
  uint16_t expected_len;
  uint16_t recv_crc;
  uint16_t calc_crc;
  uint16_t target_id;

  if (ascii == 0 || frame == 0) {
    return PROTOCOL_PARSE_LEN_ERR;
  }

  if (!HasAsciiHead(ascii, ascii_len)) {
    return PROTOCOL_PARSE_HEAD_ERR;
  }

  if (ReadAsciiTargetId(ascii, ascii_len, &target_id)) {
    if (target_id != g_device_id && target_id != PROTOCOL_BROADCAST_ID) {
      return PROTOCOL_PARSE_IGNORE;
    }
  }

  if (!HasAsciiTail(ascii, ascii_len)) {
    return PROTOCOL_PARSE_TAIL_ERR;
  }

  if ((ascii_len & 0x01U) != 0U) {
    return PROTOCOL_PARSE_LEN_ERR;
  }

  byte_len = ascii_len / 2U;
  if (byte_len < 13U || byte_len > sizeof(bytes)) {
    return PROTOCOL_PARSE_LEN_ERR;
  }

  for (i = 0; i < byte_len; i++) {
    if (!HexToNibble(ascii[i * 2U], &hi) || !HexToNibble(ascii[i * 2U + 1U], &lo)) {
      return PROTOCOL_PARSE_LEN_ERR;
    }
    bytes[i] = (uint8_t)((hi << 4) | lo);
  }

  if (bytes[0] != 0xA5U || bytes[1] != 0xB6U) {
    return PROTOCOL_PARSE_HEAD_ERR;
  }

  if (bytes[byte_len - 2U] != 0xB6U || bytes[byte_len - 1U] != 0xA5U) {
    return PROTOCOL_PARSE_TAIL_ERR;
  }

  content_len = bytes[7];
  if (content_len > PROTOCOL_MAX_CONTENT_LEN) {
    return PROTOCOL_PARSE_LEN_ERR;
  }

  expected_len = (uint16_t)(13U + content_len);
  if (byte_len != expected_len) {
    return PROTOCOL_PARSE_LEN_ERR;
  }

  target_id = ((uint16_t)bytes[2] << 8) | bytes[3];

  if (bytes[8] != PROTOCOL_VERSION) {
    return PROTOCOL_PARSE_VERSION_ERR;
  }

  recv_crc = ((uint16_t)bytes[9U + content_len] << 8) | bytes[10U + content_len];
  calc_crc = Protocol_CRC16_Modbus(bytes, (uint16_t)(9U + content_len));
  if (recv_crc != calc_crc) {
    return PROTOCOL_PARSE_CRC_ERR;
  }

  frame->target_id = target_id;
  frame->frame_type = bytes[4];
  frame->cmd = ((uint16_t)bytes[5] << 8) | bytes[6];
  frame->content_len = content_len;
  frame->version = bytes[8];

  for (i = 0; i < content_len; i++) {
    frame->content[i] = bytes[9U + i];
  }

  return PROTOCOL_PARSE_OK;
}

uint16_t Protocol_BuildAsciiFrame(uint16_t device_id, uint8_t frame_type, uint16_t cmd,
                                  const uint8_t *content, uint8_t content_len,
                                  uint8_t *ascii_out, uint16_t ascii_max)
{
  uint8_t bytes[160];
  uint16_t byte_len;
  uint16_t crc;
  uint16_t i;
  uint16_t pos;

  if (ascii_out == 0 || content_len > PROTOCOL_MAX_CONTENT_LEN) {
    return 0;
  }

  byte_len = (uint16_t)(13U + content_len);
  if (ascii_max < (uint16_t)(byte_len * 2U) || byte_len > sizeof(bytes)) {
    return 0;
  }

  bytes[0] = 0xA5U;
  bytes[1] = 0xB6U;
  bytes[2] = (uint8_t)(device_id >> 8);
  bytes[3] = (uint8_t)device_id;
  bytes[4] = frame_type;
  bytes[5] = (uint8_t)(cmd >> 8);
  bytes[6] = (uint8_t)cmd;
  bytes[7] = content_len;
  bytes[8] = PROTOCOL_VERSION;

  for (i = 0; i < content_len; i++) {
    bytes[9U + i] = content[i];
  }

  crc = Protocol_CRC16_Modbus(bytes, (uint16_t)(9U + content_len));
  bytes[9U + content_len] = (uint8_t)(crc >> 8);
  bytes[10U + content_len] = (uint8_t)crc;
  bytes[11U + content_len] = 0xB6U;
  bytes[12U + content_len] = 0xA5U;

  pos = 0;
  for (i = 0; i < byte_len; i++) {
    ascii_out[pos++] = NibbleToHex(bytes[i] >> 4);
    ascii_out[pos++] = NibbleToHex(bytes[i]);
  }

  return pos;
}

void Protocol_WriteU32BE(uint8_t *buf, uint32_t value)
{
  buf[0] = (uint8_t)(value >> 24);
  buf[1] = (uint8_t)(value >> 16);
  buf[2] = (uint8_t)(value >> 8);
  buf[3] = (uint8_t)value;
}

void Protocol_WriteFloatBE(uint8_t *buf, float value)
{
  union {
    float f;
    uint32_t u;
  } data;

  data.f = value;
  Protocol_WriteU32BE(buf, data.u);
}
