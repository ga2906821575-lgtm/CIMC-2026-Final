#ifndef __ADC_H__
#define __ADC_H__

#include "HeaderFiles.h"

#define ADC_RCU         RCU_ADC1
#define ADC_GPIO_RCU    RCU_GPIOC
#define ADC_GPIO_PORT   GPIOC
#define ADC_GPIO_PIN    GPIO_PIN_0
#define ADC_CHANNEL     ADC_CHANNEL_10
#define ADCX            ADC1

void ADC_Init(void);
uint16_t ADC_Read_Value(void);

#endif
