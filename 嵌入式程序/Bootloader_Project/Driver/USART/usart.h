/************************************************************
 * 文件：usart.h
 * 平台：CIMC IHD V1.0
 * 说明：RS485 通信驱动头文件 (USART1 + PA1 方向控制)
 *       从 master_project 适配而来，保留原文件名以兼容 Keil 工程
 ************************************************************/
#ifndef __USART_H__
#define __USART_H__

/************************* 头文件 *************************/
#include "HeaderFiles.h"

/************************* 宏定义 *************************/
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

/************************* 全局变量 ************************/
extern uint8_t  rs485_recv_buf[RS485_RECV_BUF_SIZE];
extern uint16_t rs485_recv_len;
extern uint8_t  rs485_frame_ready;

/************************* 函数声明 ************************/
void     RS485_Init(void);
void     RS485_InitWithBaud(uint32_t baudrate);
void     RS485_SetDirection(uint8_t mode);
void     RS485_DeInitForJump(void);
void     RS485_SendBytes(uint8_t *buf, uint16_t len);
uint8_t  RS485_WaitTxDone(uint32_t timeout_ms);
uint8_t  RS485_HasFrame(void);
uint16_t RS485_GetFrame(uint8_t *buf, uint16_t max_len);
uint16_t RS485_GetRawCount(void);
uint8_t  RS485_HasRxError(void);
void     RS485_ClearRxError(void);
void     RS485_ClearRxState(void);
void     RS485_FlushRawData(void);
void     RS485_IRQHandler(void);

#endif
