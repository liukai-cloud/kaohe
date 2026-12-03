#include "stm32f10x.h"
#include "Key.h"
#include "Delay.h"

/**
  * @brief  按键初始化
  *
  *   K1 = PB1     K2 = PB10    K3 = PB11    K4 = PA6
  *   每个按键：一端接引脚，另一端接 GND
  *   上拉输入：不按读到 1，按下读到 0
  *
  *   注意：PB1/PB10/PB11 在 GPIOB，PA5 在 GPIOA，
  *         所以要开两个端口时钟，分两次初始化
  *
  * @param  无
  * @retval 无
  */
void Key_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;			/* 上拉输入 */
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

	/* ---------- GPIOB：PB1、PB10、PB11 ---------- */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_10 | GPIO_Pin_11;
	GPIO_Init(GPIOB, &GPIO_InitStructure);

	/* ---------- GPIOA：PA6 ---------- */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
	GPIO_Init(GPIOA, &GPIO_InitStructure);
}

/**
  * @brief  读按键
  * @retval 0 = 没按
  *         1 = K1 (PB1)
  *         2 = K2 (PB10)
  *         3 = K3 (PB11)
  *         4 = K4 (PA6)
  */
uint8_t Key_GetNum(void)
{
	uint8_t KeyNum = 0;

	/* ---------------- K1 = PB1 ---------------- */
	if(GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_1)==0)
	{
		Delay_ms(20);
		while (GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_1)==0);
		Delay_ms(20);
		KeyNum=1;
	}

	/* ---------------- K2 = PB10 ---------------- */
	if(GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_10)==0)
	{
		Delay_ms(20);
		while (GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_10)==0);
		Delay_ms(20);
		KeyNum=2;
	}

	/* ---------------- K3 = PB11 ---------------- */
	if(GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_11)==0)
	{
		Delay_ms(20);
		while (GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_11)==0);
		Delay_ms(20);
		KeyNum=3;
	}

	/* ---------------- K4 = PA6 ---------------- */
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_6)==0)
	{
		Delay_ms(20);
		while (GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_6)==0);
		Delay_ms(20);
		KeyNum=4;
	}

	return KeyNum;
}
