#include "stm32f10x.h"
#include "Track.h"

/* ============================================================================
 *  五路循迹
 *
 *      接线：  OUT1（最左） → PB3
 *              OUT2        → PB4
 *              OUT3（中）  → PB5
 *              OUT4        → PB6
 *              OUT5（最右）→ PB7
 *              VCC        → 3.3V
 *              GND        → GND
 *
 *      极性：  1 = 黑线，0 = 白底
 *
 *  ⚠️ PB3/PB4 默认是 JTAG 引脚，必须关掉 JTAG 才能当普通 IO
 * ==========================================================================*/

#define TRACK_PORT   GPIOB

#define T1   GPIO_Pin_3      /* OUT1 最左 */
#define T2   GPIO_Pin_4      /* OUT2 */
#define T3   GPIO_Pin_5      /* OUT3 中 */
#define T4   GPIO_Pin_6      /* OUT4 */
#define T5   GPIO_Pin_7      /* OUT5 最右 */

#define TRACK_MIRROR   1     /* 1 = 左右镜像（你的车需要） */


/* ---------- 模块内部状态 ---------- */
static int8_t  LastError = 0;
static int8_t  LastDir   = 1;
static uint8_t LostCnt   = 0;


void Track_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_AFIO, ENABLE);

	GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin   = T1 | T2 | T3 | T4 | T5;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(TRACK_PORT, &GPIO_InitStructure);
}


/* 读一次：bit4=OUT1(最左) ... bit0=OUT5(最右) */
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


/* 读三次，逐位三取二 */
uint8_t Track_Read(void)
{
	uint8_t a = Track_ReadOnce();
	uint8_t b = Track_ReadOnce();
	uint8_t c = Track_ReadOnce();

	return (uint8_t)((a & b) | (b & c) | (a & c));
}


/* ============================================================================
 *  误差 = 看到线的那几路的【加权平均】
 *
 *      权重：  OUT1  OUT2  OUT3  OUT4  OUT5
 *              -30   -15    0   +15   +30
 *
 *      返回值 -30（最左） ~ +30（最右）
 *
 *  例：OUT3 单独    → 0        居中
 *      OUT4 单独    → +15      偏右
 *      OUT5 单独    → +30      最右
 *      OUT1+OUT2    → -22      偏左
 *      五路全亮     → 0        横向线/十字（直行）
 * ==========================================================================*/
static const int8_t W[5] = { -30, -15, 0, +15, +30 };


int8_t Track_GetError(void)
{
	uint8_t s;
	int16_t Sum = 0;
	uint8_t Cnt = 0;
	uint8_t i;
	int8_t  e;

	s = Track_Read();

	if (s == 0)                        /* 全白 = 丢线 */
	{
		if (LostCnt < 250) LostCnt++;
		return LastError;
	}

	LostCnt = 0;

	for (i = 0; i < 5; i++)
	{
		if (s & (1 << (4 - i)))        /* bit4 = OUT1 ... bit0 = OUT5 */
		{
			Sum += W[i];
			Cnt++;
		}
	}

	e = (int8_t)(Sum / (int16_t)Cnt);

#if TRACK_MIRROR
	e = (int8_t)(-e);
#endif

	LastError = e;

	if (e > 0)       LastDir = 1;
	else if (e < 0)  LastDir = -1;

	return e;
}


uint8_t Track_IsLost(void)
{
	return (LostCnt >= 10) ? 1 : 0;
}


uint8_t Track_IsLostLong(void)
{
	return (LostCnt >= 200) ? 1 : 0;
}


uint8_t Track_GetLostCnt(void)
{
	return LostCnt;
}


int8_t Track_GetLastDir(void)
{
	return LastDir;
}
