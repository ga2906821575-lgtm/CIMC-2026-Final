#include "sys_rs485.h"
#include "rs485.h"
#include "protocol_cmd.h"
#include "sysFunction.h"

void Sys_RS485_Task(void)
{
  uint8_t  frame_buf[256];
  uint16_t frame_len;

  if (g_rs485_rx_seen) {
    g_rs485_rx_seen = 0U;
    Sys_StartupHeartbeat_Stop();
    Sys_Alarm_SuppressActiveOutput(1000U);
  }

  if (g_rs485_ota_request_seen) {
    g_rs485_ota_request_seen = 0U;
    Sys_Alarm_SuppressActiveOutput(5000U);
  }

  if (!RS485_HasFrame())
    return;

  frame_len = RS485_GetFrame(frame_buf, sizeof(frame_buf));
  if (frame_len == 0)
    return;

  while (frame_len > 0 &&
         (frame_buf[frame_len - 1] == '\r' || frame_buf[frame_len - 1] == '\n')) {
    frame_len--;
  }
  if (frame_len < sizeof(frame_buf)) {
    frame_buf[frame_len] = '\0';
  } else {
    frame_buf[sizeof(frame_buf) - 1] = '\0';
  }

  Protocol_HandleAsciiFrame(frame_buf, frame_len);
}
