#include "dac.h"

// PA4 模拟输出, 软件触发
void DAC_Init(void)
{
  rcu_periph_clock_enable(RCU_GPIOA);
  rcu_periph_clock_enable(RCU_DAC);

  gpio_mode_set(GPIOA, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, GPIO_PIN_4);

  dac_deinit(DAC0);
  dac_trigger_source_config(DAC0, DAC_OUT0, DAC_TRIGGER_SOFTWARE);
  dac_trigger_enable(DAC0, DAC_OUT0);
  dac_wave_mode_config(DAC0, DAC_OUT0, DAC_WAVE_DISABLE);
  dac_output_buffer_enable(DAC0, DAC_OUT0);
  dac_enable(DAC0, DAC_OUT0);
}

void DAC_Output_Value(uint16_t value)
{
  dac_data_set(DAC0, DAC_OUT0, DAC_ALIGN_12B_R, value);
  dac_software_trigger_enable(DAC0, DAC_OUT0);
}
