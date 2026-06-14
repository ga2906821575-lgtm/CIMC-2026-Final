#ifndef __PROTOCOL_CRC16_H__
#define __PROTOCOL_CRC16_H__

#include <stdint.h>

uint16_t Protocol_CRC16_Modbus(const uint8_t *buf, uint16_t len);

#endif
