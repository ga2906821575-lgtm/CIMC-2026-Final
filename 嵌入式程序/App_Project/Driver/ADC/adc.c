#include "adc.h"

// PC0, Ch10, 连续模式, 软件触发, 带超时保护
void ADC_Init(void)
{
  rcu_periph_clock_enable(ADC_GPIO_RCU);
  rcu_periph_clock_enable(ADC_RCU);
  gpio_mode_set(ADC_GPIO_PORT, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, ADC_GPIO_PIN);

  adc_deinit();
  adc_clock_config(ADC_ADCCK_PCLK2_DIV8);
  adc_sync_mode_config(ADC_SYNC_MODE_INDEPENDENT);
  adc_special_function_config(ADCX, ADC_SCAN_MODE, DISABLE);
  adc_special_function_config(ADCX, ADC_CONTINUOUS_MODE, ENABLE);
  adc_data_alignment_config(ADCX, ADC_DATAALIGN_RIGHT);
  adc_channel_length_config(ADCX, ADC_ROUTINE_CHANNEL, 1);
  adc_routine_channel_config(ADCX, 0, ADC_CHANNEL, ADC_SAMPLETIME_56);
  adc_external_trigger_config(ADCX, ADC_ROUTINE_CHANNEL, EXTERNAL_TRIGGER_DISABLE);
  adc_enable(ADCX);
  delay_1ms(1);
  adc_calibration_enable(ADCX);
}

uint16_t ADC_Read_Value(void)
{
  uint32_t timeout = 500000;
  adc_software_trigger_enable(ADCX, ADC_ROUTINE_CHANNEL);
  while (!adc_flag_get(ADCX, ADC_FLAG_EOC) && timeout)
    timeout--;
  adc_flag_clear(ADCX, ADC_FLAG_EOC);
  return adc_routine_data_read(ADCX);
}
