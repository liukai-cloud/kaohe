#include "stm32f10x.h"
#include "Motor.h"

/* ============================================================================
 *  实际接线（已改成两路都能 PWM）
 *
 *   A 路（左轮）                          B 路（右轮）
 *      PWMA = PA2 (TIM2_CH3)                 PWMB = PA3 (TIM2_CH4)   ★ 从 PB14 挪过来
 *      AIN1 = PA5                            BIN1 = PB12
 *      AIN2 = PA4                            BIN2 = PB13
 *
 *   STBY = 3.3V
 *
 *   PWM：72MHz / 72 = 1MHz，ARR = 99 → 10kHz（超出人耳，电机不啸叫）
 *
 *   方向：IN1=0 IN2=1 前进（你的电机线序）
 * ==========================================================================*/

/* ---------- A 路（左轮）---------- */
#define A_PORT   GPIOA
#define A_PWM    GPIO_Pin_2      /* TIM2_CH3 */
#define A_IN1    GPIO_Pin_5
#define A_IN2    GPIO_Pin_4

/* ---------- B 路（右轮）---------- */
#define B_PORT   GPIOA
#define B_PWM    GPIO_Pin_3      /* TIM2_CH4  ★ 改了 */
#define B_IN1    GPIO_Pin_12     /* 注意：这俩在 GPIOB */
#define B_IN2    GPIO_Pin_13

#define B_DIR_PORT   GPIOB


void Motor_Init(void)
{
	GPIO_InitTypeDef        GPIO_InitStructure;
	TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
	TIM_OCInitTypeDef       TIM_OCInitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

	/* ---------- PA2 / PA3 复用推挽（PWM 输出） ---------- */
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Pin   = A_PWM | B_PWM;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	/* ---------- 方向脚：普通推挽 ---------- */
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;

	GPIO_InitStructure.GPIO_Pin = A_IN1 | A_IN2;
	GPIO_Init(A_PORT, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = B_IN1 | B_IN2;
	GPIO_Init(B_DIR_PORT, &GPIO_InitStructure);

	/* ---------- TIM2：10kHz ---------- */
	TIM_TimeBaseStructure.TIM_Period        = 99;
	TIM_TimeBaseStructure.TIM_Prescaler     = 71;
	TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
	TIM_TimeBaseStructure.TIM_CounterMode   = TIM_CounterMode_Up;
	TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);

	TIM_OCInitStructure.TIM_OCMode      = TIM_OCMode_PWM1;
	TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
	TIM_OCInitStructure.TIM_OCPolarity  = TIM_OCPolarity_High;
	TIM_OCInitStructure.TIM_Pulse       = 0;

	TIM_OC3Init(TIM2, &TIM_OCInitStructure);              /* CH3 = PA2 */
	TIM_OC4Init(TIM2, &TIM_OCInitStructure);              /* CH4 = PA3 */

	TIM_OC3PreloadConfig(TIM2, TIM_OCPreload_Enable);
	TIM_OC4PreloadConfig(TIM2, TIM_OCPreload_Enable);

	TIM_ARRPreloadConfig(TIM2, ENABLE);
	TIM_Cmd(TIM2, ENABLE);

	Motor_Stop();
}


void Motor_Stop(void)
{
	GPIO_ResetBits(A_PORT, A_IN1 | A_IN2);
	GPIO_ResetBits(B_DIR_PORT, B_IN1 | B_IN2);
	TIM_SetCompare3(TIM2, 0);
	TIM_SetCompare4(TIM2, 0);
}


static void Motor_A(int16_t Speed)            /* 左轮 */
{
	if (Speed > 99)  Speed = 99;
	if (Speed < -99) Speed = -99;

	if (Speed > 0)                            /* 前进：IN1=0 IN2=1 */
	{
		GPIO_ResetBits(A_PORT, A_IN1);
		GPIO_SetBits(A_PORT,   A_IN2);
	}
	else if (Speed < 0)
	{
		GPIO_SetBits(A_PORT,   A_IN1);
		GPIO_ResetBits(A_PORT, A_IN2);
	}
	else
	{
		GPIO_ResetBits(A_PORT, A_IN1 | A_IN2);
	}

	TIM_SetCompare3(TIM2, (uint16_t)((Speed >= 0) ? Speed : -Speed));
}


static void Motor_B(int16_t Speed)            /* 右轮 */
{
	if (Speed > 99)  Speed = 99;
	if (Speed < -99) Speed = -99;

	if (Speed > 0)
	{
		GPIO_ResetBits(B_DIR_PORT, B_IN1);
		GPIO_SetBits(B_DIR_PORT,   B_IN2);
	}
	else if (Speed < 0)
	{
		GPIO_SetBits(B_DIR_PORT,   B_IN1);
		GPIO_ResetBits(B_DIR_PORT, B_IN2);
	}
	else
	{
		GPIO_ResetBits(B_DIR_PORT, B_IN1 | B_IN2);
	}

	TIM_SetCompare4(TIM2, (uint16_t)((Speed >= 0) ? Speed : -Speed));
}


/* ============================================================================
 *  死区补偿
 *
 *  TT 电机在占空比低于约 20~25% 时转不动（死区）。
 *  巡线时内侧轮的速度经常被算到 10% 左右，结果就是"那个轮子不转"。
 *
 *  解决办法：只要速度不为 0，就至少给 MIN_PWM，保证能转起来。
 * ==========================================================================*/
#define MIN_PWM   25

static int16_t Motor_DeadZone(int16_t Speed)
{
	if (Speed > 0 && Speed <  MIN_PWM) return  MIN_PWM;
	if (Speed < 0 && Speed > -MIN_PWM) return -MIN_PWM;
	return Speed;
}


void Motor_SetSpeed(int16_t Left, int16_t Right)
{
	Motor_A(Motor_DeadZone(Left));
	Motor_B(Motor_DeadZone(Right));
}
