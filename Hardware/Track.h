#ifndef __TRACK_H
#define __TRACK_H

#include "stm32f10x.h"

void    Track_Init(void);
uint8_t Track_Read(void);        /* bit2=左 bit1=中 bit0=右 */
int8_t  Track_GetError(void);    /* -30(左) ~ +30(右)，0=居中（已镜像） */
uint8_t Track_IsLost(void);      /* 1 = 连续丢线约 100ms */
uint8_t Track_IsLostLong(void);  /* 1 = 连续丢线超过 2s */
uint8_t Track_GetLostCnt(void);  /* 连续丢线计数（10ms/次） */
int8_t  Track_GetLastDir(void);  /* +1 = 上次线在右，-1 = 左 */

#endif