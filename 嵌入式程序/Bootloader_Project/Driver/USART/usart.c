/************************************************************
 * 文件：usart.c
 * 平台：CIMC IHD V1.0
 * 说明：RS485 通信驱动 (USART1 + PA1 方向控制)
 *       从 master_project 适配而来，保留原文件名以兼容 Keil 工程
 ************************************************************/
#include "usart.h"

/************************* 本地宏 *************************/
#define RS485_RX_RAW_SIZE    512
#define RS485_FRAME_SIZE     512
#define RS485_FW_BLOCK_SIZE  256
#define RS485_FRAME_QUEUE_COUNT 16

/************************* 全局变量 ************************/
uint8_t  rs485_recv_buf[RS485_FRAME_SIZE] = {0};
uint16_t rs485_recv_len = 0;
uint8_t  rs485_frame_ready = 0;

static uint8_t  rs485_frame_queue[RS485_FRAME_QUEUE_COUNT][RS485_FRAME_SIZE];
static uint16_t rs485_frame_len_queue[RS485_FRAME_QUEUE_COUNT];
static volatile uint8_t rs485_frame_head = 0;
static volatile uint8_t rs485_frame_tail = 0;
static volatile uint8_t rs485_frame_count = 0;
static volatile uint8_t rs485_rx_error = 0;

static uint8_t  rs485_tx_buf[256];
static uint16_t rs485_tx_len = 0;
static uint16_t rs485_tx_idx = 0;
static uint8_t  rs485_tx_busy = 0;

static uint8_t  rs485_rx_raw[RS485_RX_RAW_SIZE];
static uint16_t rs485_rx_cnt = 0;

static void RS485_QueueRawData(void)
{
    uint16_t copy_len;

    if (rs485_rx_cnt == 0U) {
        return;
    }

    copy_len = (rs485_rx_cnt < RS485_FRAME_SIZE) ? rs485_rx_cnt : RS485_FRAME_SIZE;

    if (rs485_frame_count < RS485_FRAME_QUEUE_COUNT) {
        memcpy(rs485_frame_queue[rs485_frame_head], rs485_rx_raw, copy_len);
        rs485_frame_len_queue[rs485_frame_head] = copy_len;
        rs485_frame_head++;
        if (rs485_frame_head >= RS485_FRAME_QUEUE_COUNT) {
            rs485_frame_head = 0U;
        }
        rs485_frame_count++;

        memcpy(rs485_recv_buf, rs485_rx_raw, copy_len);
        rs485_recv_len = copy_len;
        rs485_frame_ready = 1U;
    } else {
        rs485_rx_error = 1U;
    }

    rs485_rx_cnt = 0U;
}

/************************************************************
 * Function :       RS485_Init
 * Comment  :       RS485 初始化 (USART1 + PA1 方向控制)
 ************************************************************/
void RS485_Init(void)
{
    RS485_InitWithBaud(19200U);
}

/************************************************************
 * Function :       RS485_InitWithBaud
 * Comment  :       RS485 初始化并指定波特率
 ************************************************************/
void RS485_InitWithBaud(uint32_t baudrate)
{
    nvic_irq_enable(USART1_IRQn, 5, 0);

    rcu_periph_clock_enable(RS485_USART_RCU);
    rcu_periph_clock_enable(RS485_GPIO_RCU);
    rcu_periph_clock_enable(RS485_DIR_RCU);

    /* PA1 方向控制初始化 */
    gpio_mode_set(RS485_DIR_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, RS485_DIR_PIN);
    gpio_output_options_set(RS485_DIR_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, RS485_DIR_PIN);
    gpio_bit_reset(RS485_DIR_PORT, RS485_DIR_PIN);

    /* PA2 TX 配置 */
    gpio_mode_set(RS485_GPIO_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, RS485_TX_PIN);
    gpio_output_options_set(RS485_GPIO_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, RS485_TX_PIN);
    gpio_bit_set(RS485_GPIO_PORT, RS485_TX_PIN);
    gpio_af_set(RS485_GPIO_PORT, GPIO_AF_7, RS485_TX_PIN);
    gpio_mode_set(RS485_GPIO_PORT, GPIO_MODE_AF, GPIO_PUPD_PULLUP, RS485_TX_PIN);

    /* PA3 RX 配置 */
    gpio_af_set(RS485_GPIO_PORT, GPIO_AF_7, RS485_RX_PIN);
    gpio_mode_set(RS485_GPIO_PORT, GPIO_MODE_AF, GPIO_PUPD_PULLUP, RS485_RX_PIN);
    gpio_output_options_set(RS485_GPIO_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, RS485_RX_PIN);

    /* USART1 参数 */
    usart_deinit(RS485_USART);
    usart_baudrate_set(RS485_USART, baudrate);
    usart_word_length_set(RS485_USART, USART_WL_8BIT);
    usart_stop_bit_set(RS485_USART, USART_STB_1BIT);
    usart_parity_config(RS485_USART, USART_PM_NONE);
    usart_transmit_config(RS485_USART, USART_TRANSMIT_ENABLE);
    usart_receive_config(RS485_USART, USART_RECEIVE_ENABLE);

    /* 使能中断 */
    usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_enable(RS485_USART, USART_INT_IDLE);
    usart_enable(RS485_USART);
}

/************************************************************
 * Function :       RS485_SetDirection
 * Comment  :       RS485 方向控制 (高=发送, 低=接收)
 ************************************************************/
void RS485_SetDirection(uint8_t mode)
{
    if (mode)
        gpio_bit_set(RS485_DIR_PORT, RS485_DIR_PIN);
    else
        gpio_bit_reset(RS485_DIR_PORT, RS485_DIR_PIN);
    delay_1ms(1);
}

/************************************************************
 * Function :       RS485_DeInitForJump
 * Comment  :       跳转 App 前关闭 Bootloader 的 USART 中断状态
 ************************************************************/
void RS485_DeInitForJump(void)
{
    usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_disable(RS485_USART, USART_INT_IDLE);
    usart_interrupt_disable(RS485_USART, USART_INT_TBE);
    usart_interrupt_disable(RS485_USART, USART_INT_TC);

    (void)usart_data_receive(RS485_USART);

    rs485_recv_len = 0U;
    rs485_frame_ready = 0U;
    rs485_frame_head = 0U;
    rs485_frame_tail = 0U;
    rs485_frame_count = 0U;
    rs485_rx_cnt = 0U;
    rs485_rx_error = 0U;
    rs485_tx_len = 0U;
    rs485_tx_idx = 0U;
    rs485_tx_busy = 0U;

    RS485_SetDirection(RS485_RECV_MODE);
    NVIC_ClearPendingIRQ(USART1_IRQn);
}

/************************************************************
 * Function :       RS485_SendBytes
 * Comment  :       RS485 异步发送数据
 ************************************************************/
void RS485_SendBytes(uint8_t *buf, uint16_t len)
{
    if (len == 0 || len > sizeof(rs485_tx_buf))
        return;

    while (rs485_tx_busy);

    rs485_tx_busy = 1;
    RS485_SetDirection(RS485_SEND_MODE);

    usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_disable(RS485_USART, USART_INT_IDLE);

    memcpy(rs485_tx_buf, buf, len);
    rs485_tx_len = len;
    rs485_tx_idx = 0;

    usart_interrupt_enable(RS485_USART, USART_INT_TBE);
}

/************************************************************
 * Function :       RS485_WaitTxDone
 * Comment  :       等待异步发送完成
 ************************************************************/
uint8_t RS485_WaitTxDone(uint32_t timeout_ms)
{
    while (rs485_tx_busy) {
        if (timeout_ms == 0U) {
            return 0;
        }
        delay_1ms(1);
        timeout_ms--;
    }

    RS485_SetDirection(RS485_RECV_MODE);
    return 1;
}

/************************************************************
 * Function :       RS485_HasFrame
 * Comment  :       检查是否有帧可读
 ************************************************************/
uint8_t RS485_HasFrame(void)
{
    return (rs485_frame_count > 0U);
}

/************************************************************
 * Function :       RS485_GetFrame
 * Comment  :       获取一帧数据
 ************************************************************/
uint16_t RS485_GetFrame(uint8_t *buf, uint16_t max_len)
{
    uint16_t copy_len;

    if (rs485_frame_count == 0U)
        return 0;

    usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_disable(RS485_USART, USART_INT_IDLE);

    if (rs485_frame_count == 0U) {
        usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
        usart_interrupt_enable(RS485_USART, USART_INT_IDLE);
        return 0;
    }

    copy_len = (rs485_frame_len_queue[rs485_frame_tail] < max_len)
               ? rs485_frame_len_queue[rs485_frame_tail] : max_len;
    memcpy(buf, rs485_frame_queue[rs485_frame_tail], copy_len);

    memcpy(rs485_recv_buf, rs485_frame_queue[rs485_frame_tail], copy_len);
    rs485_recv_len = copy_len;

    rs485_frame_tail++;
    if (rs485_frame_tail >= RS485_FRAME_QUEUE_COUNT) {
        rs485_frame_tail = 0U;
    }
    rs485_frame_count--;
    rs485_frame_ready = (rs485_frame_count > 0U) ? 1U : 0U;

    usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_enable(RS485_USART, USART_INT_IDLE);

    return copy_len;
}

uint16_t RS485_GetRawCount(void)
{
    uint16_t count;

    usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_disable(RS485_USART, USART_INT_IDLE);
    count = rs485_rx_cnt;
    usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_enable(RS485_USART, USART_INT_IDLE);

    return count;
}

uint8_t RS485_HasRxError(void)
{
    return rs485_rx_error;
}

void RS485_ClearRxError(void)
{
    rs485_rx_error = 0U;
}

void RS485_ClearRxState(void)
{
    usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_disable(RS485_USART, USART_INT_IDLE);

    rs485_recv_len = 0U;
    rs485_frame_ready = 0U;
    rs485_frame_head = 0U;
    rs485_frame_tail = 0U;
    rs485_frame_count = 0U;
    rs485_rx_cnt = 0U;
    rs485_rx_error = 0U;

    (void)usart_data_receive(RS485_USART);

    usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_enable(RS485_USART, USART_INT_IDLE);
}

void RS485_FlushRawData(void)
{
    usart_interrupt_disable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_disable(RS485_USART, USART_INT_IDLE);
    RS485_QueueRawData();
    usart_interrupt_enable(RS485_USART, USART_INT_RBNE);
    usart_interrupt_enable(RS485_USART, USART_INT_IDLE);
}

/************************************************************
 * Function :       RS485_IRQHandler
 * Comment  :       RS485 中断处理
 ************************************************************/
void RS485_IRQHandler(void)
{
    /* 发送中断 TBE */
    if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_TBE)) {
        if (rs485_tx_idx < rs485_tx_len) {
            usart_data_transmit(RS485_USART, rs485_tx_buf[rs485_tx_idx]);
            rs485_tx_idx++;
        } else {
            usart_interrupt_disable(RS485_USART, USART_INT_TBE);
            usart_interrupt_enable(RS485_USART, USART_INT_TC);
        }
    }

    /* 发送完成 TC */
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

    /* 接收中断 RBNE */
    if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_RBNE) != RESET) {
        uint8_t data = (uint8_t)usart_data_receive(RS485_USART);
        if (rs485_rx_cnt < RS485_RX_RAW_SIZE) {
            rs485_rx_raw[rs485_rx_cnt++] = data;
            if (rs485_rx_cnt >= RS485_FW_BLOCK_SIZE) {
                RS485_QueueRawData();
            }
        } else {
            rs485_rx_error = 1U;
            rs485_rx_cnt = 0U;
        }
    }

    /* IDLE 中断（帧结束） */
    if (usart_interrupt_flag_get(RS485_USART, USART_INT_FLAG_IDLE) != RESET) {
        if (rs485_rx_cnt != 0U) {
            RS485_QueueRawData();
        }
        usart_data_receive(RS485_USART);
    }
}

/************************************************************
 * Function :       USART1_IRQHandler
 * Comment  :       USART1 中断向量
 ************************************************************/
void USART1_IRQHandler(void)
{
    RS485_IRQHandler();
}

/****************************End*****************************/
