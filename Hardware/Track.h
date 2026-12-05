#ifndef __TRACK_H
#define __TRACK_H

#include "stm32f10x.h"

void    Track_Init(void);
uint8_t Track_Read(void);       /* bit4=OUT1  ...  bit0=OUT5 */

#endif
