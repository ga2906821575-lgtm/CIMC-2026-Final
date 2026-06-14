#include "protocol_crc16.h"

uint16_t Protocol_CRC16_Modbus(const uint8_t *buf, uint16_t len)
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
