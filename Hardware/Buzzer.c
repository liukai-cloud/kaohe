#include "stm32f10x.h"
#include "Buzzer.h"
#include "Delay.h"

/* ============================================================================
 *  蜂鸣器接线
 *      I/O = PB0
 *      VCC = 3.3V
 *      GND = GND
 *
 *  如果模块是【低电平触发】（接 3.3V 就响），把 BUZZER_ON_LEVEL 改成 0
 * ==========================================================================*/

#define BUZZER_PORT      GPIOB
#define BUZZER_PIN       GPIO_Pin_0

#define BUZZER_ON_LEVEL  0        /* 0 = 低电平响（你这块模块）  1 = 高电平响 */


void Buzzer_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin   = BUZZER_PIN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(BUZZER_PORT, &GPIO_InitStructure);

	Buzzer_Off();
}

void Buzzer_On(void)
{
	GPIO_WriteBit(BUZZER_PORT, BUZZER_PIN, (BitAction)BUZZER_ON_LEVEL);
}

void Buzzer_Off(void)
{
	GPIO_WriteBit(BUZZER_PORT, BUZZER_PIN, (BitAction)(!BUZZER_ON_LEVEL));
}

/* 响一声（阻塞 ms 毫秒） */
void Buzzer_Beep(uint16_t ms)
{
	Buzzer_On();
	Delay_ms(ms);
	Buzzer_Off();
}
