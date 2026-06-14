#include "rs485.h"

#define RS485_SEND_BUSY_TIMEOUT_MS  100U

volatile uint8_t  rs485_recv_buf[RS485_RECV_BUF_SIZE] = {0};
volatile uint16_t rs485_recv_len = 0;
volatile uint8_t  rs485_frame_ready = 0;
volatile uint32_t g_rs485_rx_byte_count = 0;
volatile uint32_t g_rs485_rx_frame_count = 0;
volatile uint32_t g_rs485_tx_count = 0;
volatile uint32_t g_rs485_error_count = 0;
volatile uint32_t g_rs485_tx_timeout_count = 0;
volatile uint8_t  g_rs485_rx_seen = 0;
volatile uint8_t  g_rs485_ota_request_seen = 0;

static volatile uint8_t  rs485_tx_buf[512];
static volatile uint16_t rs485_tx_len = 0;
static volatile uint16_t rs485_tx_idx = 0;
static volatile uint8_t  rs485_tx_busy = 0;

static volatile uint8_t  rs485_rx_raw[128];
static volatile uint8_t  rs485_rx_cnt = 0;

static void RS485_CheckOtaRequestPrefix(void)
{
  if (rs485_rx_cnt < 14U) {
    return;
  }

  if (rs485_rx_raw[0] == 'A' && rs485_rx_raw[1] == '5' &&
      rs485_rx_raw[2] == 'B' && rs485_rx_raw[3] == '6' &&
      rs485_rx_raw[8] == '0' && rs485_rx_raw[9] == '1' &&
      rs485_rx_raw[10] == '0' && rs485_rx_raw[11] == '5' &&
      rs485_rx_raw[12] == '0' && rs485_rx_raw[13] == '1') {
    g_rs485_ota_request_seen = 1U;
  }
}

// PA1控制485方向，高电平发送，低电平接收
void RS485_Init(void)
{
  nvic_irq_enable(USART1_IRQn, 5, 0);

  rcu_periph_clock_enable(RS485_USART_RCU);
  rcu_periph_clock_enable(RS485_GPIO_RCU);
  rcu_periph_clock_enable(RS485_DIR_RCU);

  gpio_mode_set(RS485_DIR_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, RS485_DIR_PIN);
  gpio_output_options_set(RS485_DIR_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, RS485_DIR_PIN);
  gpio_bit_reset(RS485_DIR_PORT, RS485_DIR_PIN);

  gpio_mode_set(RS485_GPIO_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, RS485_TX_PIN);
  gpio_output_options_set(RS485_GPIO_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, RS485_TX_PIN);
  gpio_bit_set(RS485_GPIO_PORT, RS485_TX_PIN);
  gpio_af_set(RS485_GPIO_PORT, GPIO_AF_7, RS485_TX_PIN);
  gpio_mode_set(RS485_GPIO_PORT, GPIO_MODE_AF, GPIO_PUPD_PULLUP, RS485_TX_PIN);

  gpio_af_set(RS485_GPIO_PORT, GPIO_AF_7, RS485_RX_PIN);
  gpio_mode_set(RS485_GPIO_PORT, GPIO_MODE_AF, GPIO_PUPD_PULLUP, RS485_RX_PIN);
  gpio_output_options_set(RS485_GPIO_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, RS485_RX_PIN);

  usart_deinit(RS485_USART);
  usart_baudrate_set(RS485_USART, Sys_Param_BaudCodeToValue(g_baud_code));
  usart_word_length_set(RS485_USART, USART_WL_8BIT);
  usart_stop_bit_set(RS485_USART, USART_STB_1BIT);
  usart_parity_config(RS485_USART, USART_PM_NONE);
  usart_transmit_config(RS485_USART, USART_TRANSMIT_ENABLE);
  usart_receive_config(RS485_USART, USART_RECEIVE_ENABLE);

  usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
  usart_interrupt_enable(RS485_USART, USART_INT_IDLE);
  usart_enable(RS485_USART);
}

void RS485_SetDirection(uint8_t mode)
{
  if (mode)
    gpio_bit_set(RS485_DIR_PORT, RS485_DIR_PIN);
  else
    gpio_bit_reset(RS485_DIR_PORT, RS485_DIR_PIN);
  delay_1ms(1);
}

void RS485_SendBytes(uint8_t *buf, uint16_t len)
{
  uint32_t start_tick;
  uint16_t i;

  if (len == 0 || len > sizeof(rs485_tx_buf))
    return;

  start_tick = GetSysTick();
  while (rs485_tx_busy) {
    if (GetSysTick() - start_tick >= RS485_SEND_BUSY_TIMEOUT_MS) {
      g_rs485_tx_timeout_count++;
      g_rs485_error_count++;
      return;
    }
  }

  rs485_tx_busy = 1;
  RS485_SetDirection(RS485_SEND_MODE);

  usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
  usart_interrupt_disable(RS485_USART, USART_INT_IDLE);

  for (i = 0; i < len; i++) {
    rs485_tx_buf[i] = buf[i];
  }
  rs485_tx_len = len;
  rs485_tx_idx = 0;
  g_rs485_tx_count++;

  usart_interrupt_enable(RS485_USART, USART_INT_TBE);
}

uint8_t RS485_SendTextBlocking(const char *str)
{
  uint16_t len = 0U;

  if (str == 0) {
    return 0U;
  }

  while (str[len] != '\0') {
    len++;
  }

  if (len == 0U || len > sizeof(rs485_tx_buf)) {
    return 0U;
  }

  RS485_SendBytes((uint8_t *)str, len);
  return RS485_WaitTxDone(1000U);
}

uint8_t RS485_WaitTxDone(uint32_t timeout_ms)
{
  uint32_t start_tick = GetSysTick();

  while (rs485_tx_busy) {
    if (GetSysTick() - start_tick >= timeout_ms) {
      g_rs485_tx_timeout_count++;
      g_rs485_error_count++;
      return 0;
    }
  }

  RS485_SetDirection(RS485_RECV_MODE);
  return 1;
}

uint8_t RS485_HasFrame(void)
{
  return rs485_frame_ready;
}

uint16_t RS485_GetFrame(uint8_t *buf, uint16_t max_len)
{
  uint16_t copy_len;
  uint16_t i;

  if (!rs485_frame_ready)
    return 0;

  usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
  usart_interrupt_disable(RS485_USART, USART_INT_IDLE);

  copy_len = (rs485_recv_len < max_len) ? rs485_recv_len : max_len;
  for (i = 0; i < copy_len; i++) {
    buf[i] = rs485_recv_buf[i];
  }

  rs485_recv_len = 0;
  rs485_frame_ready = 0;

  usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
  usart_interrupt_enable(RS485_USART, USART_INT_IDLE);

  return copy_len;
}

// 中断说明：TBE发数据，TC发完切回接收，RBNE收数据，IDLE一帧结束
void RS485_IRQHandler(void)
{
  if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_TBE)) {
    if (rs485_tx_idx < rs485_tx_len) {
      usart_data_transmit(RS485_USART, rs485_tx_buf[rs485_tx_idx]);
      rs485_tx_idx++;
    } else {
      usart_interrupt_disable(RS485_USART, USART_INT_TBE);
      usart_interrupt_enable(RS485_USART, USART_INT_TC);
    }
  }

  if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_TC)) {
    usart_interrupt_flag_clear(RS485_USART, USART_INT_FLAG_TC);
    usart_interrupt_disable(RS485_USART, USART_INT_TC);

    RS485_SetDirection(RS485_RECV_MODE);

    usart_data_receive(RS485_USART);
    rs485_rx_cnt = 0;

    usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_enable(RS485_USART, USART_INT_IDLE);

    rs485_tx_busy = 0;
  }

  if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_RBNE) != RESET) {
    uint8_t data = usart_data_receive(RS485_USART);
    g_rs485_rx_seen = 1U;
    g_rs485_rx_byte_count++;
    if (rs485_rx_cnt < sizeof(rs485_rx_raw)) {
      rs485_rx_raw[rs485_rx_cnt++] = data;
      RS485_CheckOtaRequestPrefix();
    } else {
      g_rs485_error_count++;
    }
  }

  if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_IDLE) != RESET
      && rs485_rx_cnt != 0) {
    uint16_t copy_len = (rs485_rx_cnt < RS485_RECV_BUF_SIZE)
                        ? rs485_rx_cnt : RS485_RECV_BUF_SIZE;

    uint16_t i;

    for (i = 0; i < copy_len; i++) {
      rs485_recv_buf[i] = rs485_rx_raw[i];
    }
    rs485_recv_len = copy_len;
    rs485_rx_cnt = 0;
    rs485_frame_ready = 1;
    g_rs485_rx_frame_count++;

    usart_data_receive(RS485_USART);
  }
}

void USART1_IRQHandler(void)
{
  RS485_IRQHandler();
}
