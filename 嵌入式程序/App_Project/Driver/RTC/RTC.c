/************************************************************
 * 文件：rtc.c
 * 平台：CIMC IHD V1.0
 * 说明：RTC 驱动 — LXTAL 32.768kHz
 ************************************************************/
#include "RTC.h"

#define RTC_CLOCK_SOURCE_LXTAL
#define BKP_VALUE 0x32F0

rtc_parameter_struct rtc_initpara;
__IO uint32_t prescaler_a = 0, prescaler_s = 0;
uint32_t RTCSRC_FLAG = 0;

/************************************************************
 * Function :       rtc_pre_config
 * Comment  :       RTC 时钟源配置 (LXTAL 32.768kHz)
 ************************************************************/
static void rtc_pre_config(void)
{
#if defined(RTC_CLOCK_SOURCE_IRC32K)
    rcu_osci_on(RCU_IRC32K);
    rcu_osci_stab_wait(RCU_IRC32K);
    rcu_rtc_clock_config(RCU_RTCSRC_IRC32K);
    prescaler_s = 0x13F;
    prescaler_a = 0x63;
#elif defined(RTC_CLOCK_SOURCE_LXTAL)
    rcu_osci_on(RCU_LXTAL);
    rcu_osci_stab_wait(RCU_LXTAL);
    rcu_rtc_clock_config(RCU_RTCSRC_LXTAL);
    prescaler_s = 0xFF;
    prescaler_a = 0x7F;
#else
#error RTC clock source should be defined.
#endif
    rcu_periph_clock_enable(RCU_RTC);
    rtc_register_sync_wait();
}

/************************************************************
 * Function :       rtc_setup
 * Comment  :       设置默认时间 2025-01-01 12:00:00
 ************************************************************/
static void rtc_setup(void)
{
    rtc_initpara.factor_asyn = prescaler_a;
    rtc_initpara.factor_syn = prescaler_s;
    rtc_initpara.year = 0x25;
    rtc_initpara.month = RTC_JAN;
    rtc_initpara.date = 0x01;
    rtc_initpara.day_of_week = 0x03;
    rtc_initpara.hour = 0x12;
    rtc_initpara.minute = 0x00;
    rtc_initpara.second = 0x00;
    rtc_initpara.display_format = RTC_24HOUR;
    rtc_initpara.am_pm = RTC_AM;

    rtc_init(&rtc_initpara);
    RTC_BKP0 = BKP_VALUE;
}

/************************************************************
 * Function :       rtc_show_time
 * Comment  :       读取当前 RTC 时间到 rtc_initpara 全局变量
 *                  不输出, 由业务层决定如何显示
 ************************************************************/
static void rtc_show_time(void)
{
    rtc_current_time_get(&rtc_initpara);
}

/************************************************************
 * Function :       RTC_Init
 * Comment  :       初始化 RTC, 首次上电设置默认时间
 *                  不依赖 printf/USART0
 ************************************************************/
void RTC_Init(void)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();

    rtc_pre_config();
    RTCSRC_FLAG = !GET_BITS(RCU_BDCTL, 8, 9);

    if ((BKP_VALUE != RTC_BKP0) || (0x00 == RTCSRC_FLAG))
    {
        rtc_setup();
    }
    else
    {
        rtc_show_time();
    }
    rcu_all_reset_flag_clear();
}

/************************************************************
 * Function :       RTC_SetTime
 * Comment  :       设置 RTC 时间 (BCD 格式)
 ************************************************************/
void RTC_SetTime(uint8_t year, uint8_t month, uint8_t date,
                 uint8_t hour, uint8_t minute, uint8_t second)
{
    rtc_initpara.year    = year;
    rtc_initpara.month   = month;
    rtc_initpara.date    = date;
    rtc_initpara.hour    = hour;
    rtc_initpara.minute  = minute;
    rtc_initpara.second  = second;

    rtc_init(&rtc_initpara);
}

/****************************End*****************************/
