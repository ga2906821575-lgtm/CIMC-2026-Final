#include "HeaderFiles.h"

int main(void)
{
  SCB->VTOR = 0x08011000;
  __enable_irq();
  System_Init();

  while (1) {
    static uint32_t tick = 0;
    static uint8_t  led  = 0;
    if (GetSysTick() - tick >= 500) {
      tick = GetSysTick();
      led ^= 1;
      if (led) LED1_ON(); else LED1_OFF();
    }

    Sys_RS485_Task();
    Sys_StartupHeartbeat_Task();
    Sys_Oled_Task();
    Sys_AdcDac_Task();
    Sys_ADC_Task_Run();
    Sys_AutoReport_Task();
    Sys_Alarm_Task();
    Sys_Rtc_Task();
    Sys_LowPower_Task();
  }
}
