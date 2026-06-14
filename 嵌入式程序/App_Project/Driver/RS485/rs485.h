#ifndef __RS485_H__
#define __RS485_H__

#include "HeaderFiles.h"

#define RS485_USART             USART1
#define RS485_USART_RCU         RCU_USART1
#define RS485_GPIO_PORT         GPIOA
#define RS485_GPIO_RCU          RCU_GPIOA
#define RS485_TX_PIN            GPIO_PIN_2
#define RS485_RX_PIN            GPIO_PIN_3
#define RS485_DIR_PORT          GPIOA
#define RS485_DIR_RCU           RCU_GPIOA
#define RS485_DIR_PIN           GPIO_PIN_1
#define RS485_SEND_MODE         1
#define RS485_RECV_MODE         0
#define RS485_RECV_BUF_SIZE     512

extern volatile uint8_t  rs485_recv_buf[RS485_RECV_BUF_SIZE];
extern volatile uint16_t rs485_recv_len;
extern volatile uint8_t  rs485_frame_ready;
extern volatile uint32_t g_rs485_rx_byte_count;
extern volatile uint32_t g_rs485_rx_frame_count;
extern volatile uint32_t g_rs485_tx_count;
extern volatile uint32_t g_rs485_error_count;
extern volatile uint32_t g_rs485_tx_timeout_count;
extern volatile uint8_t  g_rs485_rx_seen;
extern volatile uint8_t  g_rs485_ota_request_seen;

void     RS485_Init(void);
void     RS485_SetDirection(uint8_t mode);
void     RS485_SendBytes(uint8_t *buf, uint16_t len);
uint8_t  RS485_SendTextBlocking(const char *str);
uint8_t  RS485_WaitTxDone(uint32_t timeout_ms);
uint8_t  RS485_HasFrame(void);
uint16_t RS485_GetFrame(uint8_t *buf, uint16_t max_len);
void     RS485_IRQHandler(void);

#endif
