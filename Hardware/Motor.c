#include "stm32f10x.h"
#include "Motor.h"

/* ============================================================================
 *  实际接线
 *
 *   A 路（左轮）                          B 路（右轮）
 *      PWMA = PA2                            PWMB = PB14
 *      AIN1 = PA5                            BIN1 = PB12
 *      AIN2 = PA4                            BIN2 = PB13
 *
 *   STBY = 3.3V（硬件接死，代码不用管）
 *
 *   方向真值表（每路一样）：
 *      IN1  IN2   PWM      结果
 *       1    0    PWM      正转
 *       0    1    PWM      反转
 *       0    0     X       停止（滑行）
 *       1    1     X       刹车
 * ==========================================================================*/

/* ---------- A 路（左轮）---------- */
#define A_PORT   GPIOA
#define A_PWM    GPIO_Pin_2
#define A_IN1    GPIO_Pin_5
#define A_IN2    GPIO_Pin_4

/* ---------- B 路（右轮）---------- */
#define B_PORT   GPIOB
#define B_PWM    GPIO_Pin_14
#define B_IN1    GPIO_Pin_12
#define B_IN2    GPIO_Pin_13


/* ============================================================================
 *  初始化
 * ==========================================================================*/
void Motor_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

	/* A 路三个脚 */
	GPIO_InitStructure.GPIO_Pin = A_PWM | A_IN1 | A_IN2;
	GPIO_Init(A_PORT, &GPIO_InitStructure);

	/* B 路三个脚 */
	GPIO_InitStructure.GPIO_Pin = B_PWM | B_IN1 | B_IN2;
	GPIO_Init(B_PORT, &GPIO_InitStructure);

	Motor_Stop();
}


/* ============================================================================
 *  停止（两路全部拉低）
 * ==========================================================================*/
void Motor_Stop(void)
{
	GPIO_ResetBits(A_PORT, A_PWM | A_IN1 | A_IN2);
	GPIO_ResetBits(B_PORT, B_PWM | B_IN1 | B_IN2);
}


/* ============================================================================
 *  单路驱动
 *      Speed > 0  正转
 *      Speed < 0  反转
 *      Speed = 0  停
 * ==========================================================================*/
static void Motor_A(int16_t Speed)
{
	if (Speed > 0)                          /* 车往前走：IN1=0 IN2=1 */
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

	if (Speed != 0) GPIO_SetBits(A_PORT,   A_PWM);
	else            GPIO_ResetBits(A_PORT, A_PWM);
}

static void Motor_B(int16_t Speed)
{
	if (Speed > 0)                          /* 车往前走：IN1=0 IN2=1 */
	{
		GPIO_ResetBits(B_PORT, B_IN1);
		GPIO_SetBits(B_PORT,   B_IN2);
	}
	else if (Speed < 0)
	{
		GPIO_SetBits(B_PORT,   B_IN1);
		GPIO_ResetBits(B_PORT, B_IN2);
	}
	else
	{
		GPIO_ResetBits(B_PORT, B_IN1 | B_IN2);
	}

	if (Speed != 0) GPIO_SetBits(B_PORT,   B_PWM);
	else            GPIO_ResetBits(B_PORT, B_PWM);
}


/* ============================================================================
 *  设置两轮速度   -100 ~ +100
 * ==========================================================================*/
void Motor_SetSpeed(int16_t Left, int16_t Right)
{
	Motor_A(Left);
	Motor_B(Right);
}
