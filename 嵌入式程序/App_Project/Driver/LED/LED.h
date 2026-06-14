#ifndef __LED_H
#define __LED_H

#include "HeaderFiles.h"

#define LED1_OFF()    gpio_bit_reset(GPIOA, GPIO_PIN_5)
#define LED1_ON()     gpio_bit_set(GPIOA, GPIO_PIN_5)
#define LED2_OFF()    gpio_bit_reset(GPIOA, GPIO_PIN_6)
#define LED2_ON()     gpio_bit_set(GPIOA, GPIO_PIN_6)
#define LED3_OFF()    gpio_bit_reset(GPIOA, GPIO_PIN_7)
#define LED3_ON()     gpio_bit_set(GPIOA, GPIO_PIN_7)

void LED_Init(void);
void LED_On(void);
void LED_Off(void);

#endif
