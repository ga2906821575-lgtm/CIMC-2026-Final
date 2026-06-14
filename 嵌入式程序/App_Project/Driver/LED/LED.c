#include "LED.h"

void LED_Init(void)
{
  rcu_periph_clock_enable(RCU_GPIOA);
  gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7);
  gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7);
  gpio_bit_reset(GPIOA, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7);
}

void LED_Off(void)
{
  LED1_OFF();
  LED2_OFF();
  LED3_OFF();
}

void LED_On(void)
{
  LED1_ON();
  LED2_ON();
  LED3_ON();
}
