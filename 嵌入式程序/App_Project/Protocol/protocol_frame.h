#ifndef __PROTOCOL_FRAME_H__
#define __PROTOCOL_FRAME_H__

#include <stdint.h>

#define PROTOCOL_DEVICE_ID        0x0001U
#define PROTOCOL_BROADCAST_ID     0xFFFFU
#define PROTOCOL_VERSION          0x02U
#define PROTOCOL_BAUD_19200       0x13U
#define PROTOCOL_MAX_CONTENT_LEN  128U
#define PROTOCOL_MAX_ASCII_LEN    320U

typedef enum {
  PROTOCOL_PARSE_OK = 0,
  PROTOCOL_PARSE_IGNORE,
  PROTOCOL_PARSE_HEAD_ERR,
  PROTOCOL_PARSE_TAIL_ERR,
  PROTOCOL_PARSE_LEN_ERR,
  PROTOCOL_PARSE_VERSION_ERR,
  PROTOCOL_PARSE_CRC_ERR
} protocol_parse_result_t;

typedef struct {
  uint16_t target_id;
  uint8_t  frame_type;
  uint16_t cmd;
  uint8_t  content_len;
  uint8_t  version;
  uint8_t  content[PROTOCOL_MAX_CONTENT_LEN];
} protocol_frame_t;

uint8_t Protocol_IsMaybeAsciiFrame(const uint8_t *ascii, uint16_t ascii_len);
protocol_parse_result_t Protocol_ParseAsciiFrame(const uint8_t *ascii, uint16_t ascii_len,
                                                 protocol_frame_t *frame);
uint16_t Protocol_BuildAsciiFrame(uint16_t device_id, uint8_t frame_type, uint16_t cmd,
                                  const uint8_t *content, uint8_t content_len,
                                  uint8_t *ascii_out, uint16_t ascii_max);
void Protocol_WriteU32BE(uint8_t *buf, uint32_t value);
void Protocol_WriteFloatBE(uint8_t *buf, float value);

#endif
