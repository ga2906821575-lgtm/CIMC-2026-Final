#ifndef __GD30AD3344_H__
#define __GD30AD3344_H__

#include "HeaderFiles.h"

#define GD30AD3344_SPI                  SPI1
#define GD30AD3344_SPI_RCU              RCU_SPI1

#define GD30AD3344_GPIO_PORT            GPIOB
#define GD30AD3344_GPIO_RCU             RCU_GPIOB
#define GD30AD3344_SCK_PIN              GPIO_PIN_13
#define GD30AD3344_MISO_PIN             GPIO_PIN_14
#define GD30AD3344_MOSI_PIN             GPIO_PIN_15
#define GD30AD3344_CS_PIN               GPIO_PIN_6

#define GD30AD3344_FLASH_CS_PORT        GPIOB
#define GD30AD3344_FLASH_CS_PIN         GPIO_PIN_12

#define GD30AD3344_FSR_VOLTAGE          4.096f
#define GD30AD3344_CONVERSION_DELAY_MS  50U

void GD30AD3344_GPIO_Init(void);
void GD30AD3344_SPI_Init(void);
void GD30AD3344_CS_Low(void);
void GD30AD3344_CS_High(void);
uint16_t GD30AD3344_SPI_TxRx16(uint16_t tx_data);
void GD30AD3344_Init(void);
int16_t GD30AD3344_ReadRaw_AIN0(void);
float GD30AD3344_RawToVoltage(int16_t raw);

#endif
