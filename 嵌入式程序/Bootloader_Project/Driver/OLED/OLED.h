/************************************************************
 * 文件：OLED.h
 * 平台：CIMC IHD V1.0
 * 说明：OLED 驱动 — SSD1306 128x32
 ************************************************************/

#ifndef __OLED_H
#define __OLED_H

#include "HeaderFiles.h"

/************************* 类型定义 *************************/

#define u8 unsigned char
#define u32 unsigned int

/************************* 引脚定义 *************************/

#define OLED_SCL_PORT    GPIOB
#define OLED_SCL_PIN     GPIO_PIN_8
#define OLED_SDA_PORT    GPIOB
#define OLED_SDA_PIN     GPIO_PIN_9

#define OLED_SCLK_Set()     gpio_bit_set(OLED_SCL_PORT, OLED_SCL_PIN)
#define OLED_SCLK_Clr()     gpio_bit_reset(OLED_SCL_PORT, OLED_SCL_PIN)
#define OLED_SDIN_Set()     gpio_bit_set(OLED_SDA_PORT, OLED_SDA_PIN)
#define OLED_SDIN_Clr()     gpio_bit_reset(OLED_SDA_PORT, OLED_SDA_PIN)
#define IIC_READ_SDA        gpio_input_bit_get(OLED_SDA_PORT, OLED_SDA_PIN)

#define OLED_CMD  0
#define OLED_DATA 1

/************************ 函数声明 ************************/

void OLED_ClearPoint(u8 x, u8 y);
void I2C_Start(void);
void I2C_Stop(void);
void I2C_WaitAck(void);
void Send_Byte(u8 dat);
void OLED_WR_Byte(u8 dat, u8 mode);
void OLED_DisPlay_On(void);
void OLED_Refresh(void);
void OLED_Clear(void);
void OLED_DrawPoint(u8 x, u8 y);
void OLED_ShowChar(u8 x, u8 y, u8 chr, u8 size1);
void OLED_ShowString(u8 x, u8 y, u8 *chr, u8 size1);
void OLED_Init(void);

#endif

/****************************End*****************************/
