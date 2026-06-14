#ifndef __PROTOCOL_CMD_H__
#define __PROTOCOL_CMD_H__

#include <stdint.h>

uint8_t Protocol_HandleAsciiFrame(const uint8_t *ascii, uint16_t ascii_len);
void Protocol_SendHeartbeat(void);

#endif
