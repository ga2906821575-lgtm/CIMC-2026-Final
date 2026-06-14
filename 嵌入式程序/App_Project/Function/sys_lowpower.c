#include "sys_lowpower.h"
#include "lowpower.h"
#include "LED.h"
#include "OLED.h"
#include "rs485.h"
#include "RTC.h"

uint8_t  g_lowpower_state = 0;
uint32_t g_lowpower_enter_count = 0;
uint32_t g_lowpower_wake_count = 0;
uint8_t  g_lowpower_last_wakeup_source = 0;
volatile uint8_t g_sleep_request = 0;
volatile uint8_t g_rtc_wakeup_flag = 0;

static void Sys_Sleep_ShowStatus(const char *text)
{
  OLED_Clear();
  OLED_ShowString(0, 0, (u8 *)"2026827482", 16);
  OLED_ShowString(0, 16, (u8 *)text, 16);
  OLED_Refresh();
}

static void Sys_Sleep_ConfigRtcWakeup(void)
{
  rcu_periph_clock_enable(RCU_PMU);
  pmu_backup_write_enable();

  rtc_wakeup_disable();
  rtc_interrupt_disable(RTC_INT_WAKEUP);
  rtc_flag_clear(RTC_FLAG_WT);
  exti_interrupt_flag_clear(EXTI_22);

  exti_init(EXTI_22, EXTI_INTERRUPT, EXTI_TRIG_RISING);
  nvic_irq_enable(RTC_WKUP_IRQn, 2U, 0U);

  rtc_wakeup_clock_set(WAKEUP_CKSPRE);
  rtc_wakeup_timer_set(9U);
  rtc_interrupt_enable(RTC_INT_WAKEUP);
  g_rtc_wakeup_flag = 0;
  rtc_wakeup_enable();
}

static void Sys_Sleep_StopRtcWakeup(void)
{
  rtc_wakeup_disable();
  rtc_interrupt_disable(RTC_INT_WAKEUP);
  rtc_flag_clear(RTC_FLAG_WT);
  exti_interrupt_flag_clear(EXTI_22);
  exti_interrupt_disable(EXTI_22);
}

static void Sys_Sleep_RestoreAfterWakeup(void)
{
  SystemInit();
  SCB->VTOR = 0x08011000;
  SystemCoreClockUpdate();
  systick_config();
  RS485_Init();
}

void Sys_Sleep_Request(void)
{
  g_sleep_request = 1U;
}

void Sys_Sleep_RtcWakeupIrqHandler(void)
{
  if (rtc_flag_get(RTC_FLAG_WT) != RESET) {
    rtc_flag_clear(RTC_FLAG_WT);
    exti_interrupt_flag_clear(EXTI_22);
    g_rtc_wakeup_flag = 1U;
  }
}

static void Sys_Sleep_EnterByProtocol(void)
{
  const uint8_t wakeup_text[] = "instrument wakeup";

  g_sleep_request = 0U;
  RS485_WaitTxDone(1000U);
  delay_1ms(50);
  RS485_SetDirection(RS485_RECV_MODE);

  Sys_Sleep_ShowStatus("SLEEP");
  LED1_OFF();
  LED2_OFF();
  LED3_OFF();

  Sys_Sleep_ConfigRtcWakeup();
  g_lowpower_enter_count++;

  while (!g_rtc_wakeup_flag) {
    pmu_to_deepsleepmode(PMU_LDO_LOWPOWER, PMU_LOWDRIVER_DISABLE, WFI_CMD);
  }

  Sys_Sleep_StopRtcWakeup();
  g_lowpower_wake_count++;
  g_lowpower_last_wakeup_source = 2U;

  Sys_Sleep_RestoreAfterWakeup();
  RS485_SendBytes((uint8_t *)wakeup_text, sizeof(wakeup_text) - 1U);
  RS485_WaitTxDone(1000U);
  Sys_Sleep_ShowStatus("IDLE");
}

void Sys_LowPower_Task(void)
{
  if (g_sleep_request) {
    Sys_Sleep_EnterByProtocol();
  }
}
