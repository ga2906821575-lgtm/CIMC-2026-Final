#ifndef __LOWPOWER_H
#define __LOWPOWER_H

#include "HeaderFiles.h"

#define WAKEUP_PORT             GPIOA
#define WAKEUP_PIN              GPIO_PIN_0
#define WAKEUP_EXTI             EXTI_0
#define WAKEUP_EXTI_SOURCE      EXTI_SOURCE_PIN0
#define WAKEUP_EXTI_SOURCE_PORT EXTI_SOURCE_GPIOA

extern volatile uint8_t g_wake_flag;

void LowPower_EnterSleep(void);

#endif
