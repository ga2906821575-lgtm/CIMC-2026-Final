#ifndef __SYS_AUTOREPORT_H__
#define __SYS_AUTOREPORT_H__

#include "HeaderFiles.h"

#define AUTOREPORT_CMD_START      0x0302U
#define AUTOREPORT_CMD_STOP       0x0303U

extern uint8_t g_autoreport_enabled;
extern uint32_t g_autoreport_last_ms;

void Sys_AutoReport_Start(void);
void Sys_AutoReport_Stop(void);
void Sys_AutoReport_Task(void);
void Sys_AutoReport_SendNow(void);

#endif
