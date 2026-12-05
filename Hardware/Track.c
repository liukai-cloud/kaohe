#include "stm32f10x.h"
#include "Track.h"

/* ============================================================================
 *  五路循迹传感器接线（HJ-XJ5）
 *
 *      模块丝印           STM32
 *      OUT1  ───────────  PB3
 *      OUT2  ───────────  PB4
 *      OUT3  ───────────  PB5
 *      OUT4  ───────────  PB6
 *      OUT5  ───────────  PB7
 *      VCC   ───────────  3.3V
 *      GND   ───────────  GND
 *
 *  ★ 板子两面丝印不同（R2/R1/M/L1/L2 和 OUT1~OUT5），以【实测】为准：
 *    接好后用手指逐个遮挡，看 OLED 上哪一位变化，就知道顺序对不对。
 *
 *  返回：bit4 = OUT1 ... bit0 = OUT5
 * ==========================================================================*/

#define TRACK_PORT   GPIOB

#define T1   GPIO_Pin_3      /* OUT1 */
#define T2   GPIO_Pin_4      /* OUT2 */
#define T3   GPIO_Pin_5      /* OUT3 */
#define T4   GPIO_Pin_6      /* OUT4 */
#define T5   GPIO_Pin_7      /* OUT5 */


void Track_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;         /* 上拉输入 */
	GPIO_InitStructure.GPIO_Pin   = T1 | T2 | T3 | T4 | T5;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(TRACK_PORT, &GPIO_InitStructure);
}



/* 读一次原始值 */
static uint8_t Track_ReadOnce(void)
{
	uint8_t v = 0;

	if (GPIO_ReadInputDataBit(TRACK_PORT, T1)) v |= 0x10;
	if (GPIO_ReadInputDataBit(TRACK_PORT, T2)) v |= 0x08;
	if (GPIO_ReadInputDataBit(TRACK_PORT, T3)) v |= 0x04;
	if (GPIO_ReadInputDataBit(TRACK_PORT, T4)) v |= 0x02;
	if (GPIO_ReadInputDataBit(TRACK_PORT, T5)) v |= 0x01;

	return v;
}

/* 读三次，逐位"三取二"，滤掉单次抖动
 *   (a&b) | (b&c) | (a&c)  = 多数表决
 */
uint8_t Track_Read(void)
{
	uint8_t a = Track_ReadOnce();
	uint8_t b = Track_ReadOnce();
	uint8_t c = Track_ReadOnce();

	return (uint8_t)((a & b) | (b & c) | (a & c));
}
