#include "lowpower.h"

volatile uint8_t g_wake_flag = 0;

// PA0/EXTI0 唤醒, 唤醒后关闭 EXTI0 避免干扰正常 GPIO 扫描
void LowPower_EnterSleep(void)
{
  rcu_periph_clock_enable(RCU_PMU);
  rcu_periph_clock_enable(RCU_SYSCFG);
  rcu_periph_clock_enable(RCU_GPIOA);

  gpio_mode_set(WAKEUP_PORT, GPIO_MODE_INPUT, GPIO_PUPD_NONE, WAKEUP_PIN);
  syscfg_exti_line_config(WAKEUP_EXTI_SOURCE_PORT, WAKEUP_EXTI_SOURCE);
  exti_init(WAKEUP_EXTI, EXTI_INTERRUPT, EXTI_TRIG_RISING);
  exti_interrupt_flag_clear(WAKEUP_EXTI);
  nvic_irq_enable(EXTI0_IRQn, 2U, 0U);

  g_wake_flag = 0;
  while (!g_wake_flag) {
    pmu_to_sleepmode(WFI_CMD);
  }

  exti_interrupt_disable(WAKEUP_EXTI);
}

void EXTI0_IRQHandler(void)
{
  if (RESET != exti_interrupt_flag_get(WAKEUP_EXTI)) {
    exti_interrupt_flag_clear(WAKEUP_EXTI);
    g_wake_flag = 1;
  }
}
