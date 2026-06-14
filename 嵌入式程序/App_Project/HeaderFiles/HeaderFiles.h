#ifndef __HEADERFILES_H
#define __HEADERFILES_H

#include "gd32f4xx.h"
#include "gd32f4xx_libopt.h"
#include "systick.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

// 硬件驱动
#include "LED.h"
#include "rs485.h"
#include "OLED.h"
#include "adc.h"
#include "dac.h"
#include "RTC.h"
#include "gd30ad3344.h"

// 逻辑层
#include "sysFunction.h"
#include "sys_rs485.h"
#include "sys_oled.h"
#include "sys_adc_dac.h"
#include "sys_adc_task.h"
#include "sys_rtc.h"
#include "sys_param.h"
#include "sys_autoreport.h"
#include "sys_alarm.h"
#include "lowpower.h"
#include "sys_lowpower.h"

#endif
