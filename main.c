#include "stm32f10x.h"
#include "Delay.h"
#include "OLED.h"
#include "Serial.h"
#include "Key.h"
#include <stdio.h>
#include <stdlib.h>
#include "LED.h"
#include "Motor.h"
#include "Buzzer.h"
#include "Track.h"
#include "OLED_Chinese.h"
#include <string.h>

#define PAGE_MAIN   0
#define PAGE_LED    1
#define PAGE_INFO   2
#define PAGE_LINE   3
#define PAGE_EXT    4

#define MENU_NUM    4

uint8_t Page   = PAGE_MAIN;
uint8_t Cursor = 0;


char *MenuText[MENU_NUM] = { "LED", "INFO", "LINE", "EXTEND" };

uint8_t LedMode =0;
uint16_t BlinkCnt=0;
uint8_t BlinkPhase=0;
char *ModeTest[3]={"OFF  ","ON   ","BLINK"};

int16_t VarA=0;

/* 前置声明：Page_Show 里要调用，但定义在下面 */
void Var_Show(void);

uint8_t MotorOn = 0;

/* ---------- 巡线参数（调这三个） ---------- */
#define BASE_SPEED   35          /* 基础速度 0~99 */
#define KP           14          /* 比例系数：越大转得越急 */
#define KD           10          /* 微分系数：抑制振荡（越大刹车越狠） */
#define ERR_DEADBAND 5           /* 误差死区：小于这个值不修正 */
#define PIVOT_SPEED  35          /* 丢线时原地转向的速度 */

uint8_t LineRun = 0;

uint32_t RunMs   = 0;      /* 本圈用时（ms） */

uint8_t RingMode  = 0;   /* 1 = 下一次分岔口拐进去（K3 触发） */
static uint8_t RingTurn = 0;   /* 强制转向剩余次数 */             /* 0=停  1=巡线中 */

void Menu_Show(void)
{
	uint8_t i;

	OLED_Clear();

	for(i=0;i<MENU_NUM;i++)
	{
		if(i==Cursor) OLED_ShowChar(i+1,1,'>');
		else          OLED_ShowChar(i+1,1,' ');

		OLED_ShowChar(i+1,2,'1'+i);
		OLED_ShowString(i+1,3,MenuText[i]);
	}
}

void Page_Show(void)
{
	switch (Page)
	{
	case PAGE_MAIN:
		Menu_Show();
		break;

	case PAGE_LED:
		OLED_Clear();
		OLED_ShowString(1,1,"LED PAGE");
		OLED_ShowString(2,1,"K1:ON/OFF");
		OLED_ShowString(3,1,"K2:BLINK");
		OLED_ShowString(4,1,"K4:BACK");
		break;

	case PAGE_INFO:
		OLED_Clear();
		OLED_ShowString(1,1,"INFO PAGE");
		OLED_ShowString(2,1,"WangWeizheng");
		OLED_ShowString(3,1,"ID:32601357");
		Var_Show();                          /* 第 4 行：变量 A */
		break;

	case PAGE_LINE:
		OLED_Clear();
		OLED_ShowString(1,1,"LINE");
		OLED_ShowString(1,8,"T:");
		OLED_ShowString(1,10,"  0.0");
		OLED_ShowString(2,1,"K1:GO K3:RING");
		OLED_ShowString(3,1,"0 0 0 0 0");
		OLED_ShowString(4,1,"ERR:");
		OLED_ShowString(4,9,"ST:");
		break;
	case PAGE_EXT:
		OLED_Clear();
		OLED_ShowString(1,1,"EXTEND PAGE");
		OLED_ShowString(2,1,"TODO");
		OLED_ShowString(4,1,"K4:BACK");
		break;

	default:
		break;
	}
}



void LED_Show(void)
{
	OLED_ShowString(2,1,"MODE:     ");
	OLED_ShowString(2,6,ModeTest[LedMode]);

	OLED_ShowString(3,1,"L1:");
	OLED_ShowString(3,4,LED1_IsOn() ?"ON":"OFF");

	OLED_ShowString(3,8,"L2:");
	OLED_ShowString(3,11,LED2_IsOn() ?"ON":"OFF");

}
void Var_Show(void)
{
	OLED_ShowString(4,1,"A=      ");
	OLED_ShowSignedNum(4,3,VarA,5);
}
/* ============================================================================
 *  巡线主逻辑：读偏差 → 算两轮速度 → 输出
 *
 *   偏差 > 0（线在右）→ 左轮快、右轮慢 → 车头往右拐
 *   偏差 < 0（线在左）→ 左轮慢、右轮快 → 车头往左拐
 * ==========================================================================*/
void Line_Follow(void)
{
	int8_t  Err;
	int16_t Left, Right;
	int16_t Base;
	uint8_t Lost;

	/* ---------- 入环模式：遇到分岔（11111）就强制右转一小段 ---------- */
	if (RingMode && Track_Read() == 0x1F)
	{
		RingMode  = 0;        /* 只触发一次 */
		RingTurn  = 18;       /* 强制转向约 180ms */
	}

	if (RingTurn)
	{
		RingTurn--;
		Motor_SetSpeed(15, 55);   /* 右转进入环 */
		return;
	}

	/* ---------- 多路同时亮 = 路口/六边形顶点 → 强制直行，不进环 ---------- */
	{
		uint8_t s = Track_Read();
		uint8_t n = (uint8_t)((s & 1) + ((s >> 1) & 1) + ((s >> 2) & 1)
		                    + ((s >> 3) & 1) + ((s >> 4) & 1));

		if (n >= 4)
		{
			Motor_SetSpeed(BASE_SPEED, BASE_SPEED);   /* 直行穿过 */
			return;
		}
	}

	Err  = Track_GetError();
	Lost = Track_GetLostCnt();

	/* ============================================================
	 *  丢线处理（分三档）
	 * ==========================================================*/
	if (Lost >= 10)
	{
		if (Lost >= 200)                    /* 2 秒还找不到 → 停车保护 */
		{
			Motor_Stop();
			return;
		}

		/* 0.1 ~ 0.2 秒：先慢速直行，给"短暂遮挡/十字"一个机会 */
		if (Lost < 20)
		{
			Motor_SetSpeed(BASE_SPEED / 2, BASE_SPEED / 2);
		}
		/* 0.2 ~ 0.6 秒：原地转找线，方向按"上次看到线的方向" */
		else if (Lost < 60)
		{
			int8_t Dir;

			if (Err > 0)            Dir = +1;      /* 刚才线在右 */
			else if (Err < 0)       Dir = -1;      /* 刚才线在左 */
			else                    Dir = Track_GetLastDir();   /* 记不起来就用历史方向 */

			if (Dir > 0)
				Motor_SetSpeed(+PIVOT_SPEED, -PIVOT_SPEED);   /* 右转 */
			else
				Motor_SetSpeed(-PIVOT_SPEED, +PIVOT_SPEED);   /* 左转 */
		}
		else                                /* 0.5 秒后：慢速前进，边前进边找 */
		{
			if (Err > 0)      Motor_SetSpeed(PIVOT_SPEED, PIVOT_SPEED / 3);
			else if (Err < 0) Motor_SetSpeed(PIVOT_SPEED / 3, PIVOT_SPEED);
			else              Motor_SetSpeed(PIVOT_SPEED, PIVOT_SPEED);
		}
		return;
	}

	/* ============================================================
	 *  正常巡线（PD 控制 + 死区 + 大误差降速）
	 * ==========================================================*/
	{
		static int8_t LastErr = 0;
		int8_t  dErr;
		int16_t Out;

		/* 死区：误差很小就不修正，防止直道上来回抖 */
		if (Err > -ERR_DEADBAND && Err < ERR_DEADBAND)
		{
			Err = 0;
		}

		dErr = (int8_t)(Err - LastErr);     /* 误差的变化量 */
		LastErr = Err;

		/* PD 输出 */
		Out = (int16_t)((KP * Err + KD * dErr) / 10);

		Base = BASE_SPEED;

		if (Err >= 20 || Err <= -20)        /* 大偏差 = 急弯 → 降速 */
		{
			Base = BASE_SPEED - 15;
		}

		Left  = Base + Out;
		Right = Base - Out;
	}

	/* ★ 正常巡线时禁止反转（防"莫名回头"） */
	if (Left  < 0) Left  = 0;
	if (Right < 0) Right = 0;

	if (Left  > 99) Left  = 99;
	if (Right > 99) Right = 99;

	Motor_SetSpeed(Left, Right);
}

void Cmd_Handle(void)
{
	char *p;

	if (Serial_GetRxFlag() != 1) return;

	p = Serial_RxPacket;
	if (*p == '@') p++;                    /* 跳过 '@' */

	if (p[0] == '\0') return;              /* 空包不管 */

	/* ---------- @? 或 GET A 读取变量（c 项 3 分） ---------- */
	if (p[0] == '?' || p[0] == 'G' || p[0] == 'g')
	{
		printf("A=%d\r\n", VarA);
		return;
	}

	/* ---------- @111 设置变量并回显（b 项 3 分） ---------- */
	if ((p[0] >= '0' && p[0] <= '9') || p[0] == '-')
	{
		VarA = (int16_t)atoi(p);
		if (Page == PAGE_INFO) Var_Show();
		printf("A=%d\r\n", VarA);
		return;
	}

	printf("ERR\r\n");
}



int main(void)
{
	uint8_t key;

	OLED_Init();
	Key_Init();
	LED_Init();
	Motor_Init();
	Buzzer_Init();
	Track_Init();
	Serial_Init();
	Page_Show();

	while (1)
	{
		key = Key_GetNum();

		if (Page == PAGE_MAIN)
		{
			if (key == 1)
			{
				if (Cursor == 0) Cursor = MENU_NUM - 1;
				else             Cursor--;
				Page_Show();
			}
			else if (key == 2)
			{
				Cursor = (Cursor + 1) % MENU_NUM;
				Page_Show();
			}
			else if (key == 3)
			{
				Page = Cursor + 1;
				Page_Show();
			}
		}
		else
		{
			if(Page==PAGE_LED)
			{
				if(key==1)
				{
					if(LedMode==1)
					{
						LedMode=0;
						LED1_OFF();
						LED2_OFF();
					}
					else
					{
						LedMode=1;
						LED1_ON();
						LED2_ON();
					}

					BlinkCnt=0;
					LED_Show();
				}
				else if(key==2)
				{
					LedMode=2;
					BlinkCnt=0;
					BlinkPhase=0;
					LED1_ON();
					LED2_OFF();

					LED_Show();
				}
			}



			/* ---------- LINE 页：K1 开/停电机，K2 蜂鸣器响一声 ---------- */
			if (Page == PAGE_LINE)
			{
				if (key == 2)
				{
					Buzzer_Beep(200);            /* 响 200ms */
				}

				if (key == 3)                /* K3：下次分岔口拐进去 */
				{
					RingMode = !RingMode;

					OLED_ShowString(4, 13, "   ");
					OLED_ShowString(4, 13, RingMode ? "RNG" : "OFF");
				}
				if (key == 1)
				{
					if (LineRun)
					{
						LineRun = 0;                 /* 停止巡线 */
						Motor_Stop();
					}
					else
					{
						LineRun = 1;                 /* 开始巡线 */
						RunMs   = 0;                 /* 计时清零 */
						Buzzer_Beep(100);            /* 发车响一声 */
					}
			}
				}

			if (key == 4)
			{
				LedMode=0;
				BlinkCnt=0;

				MotorOn = 0;
				Motor_Stop();                    /* 退出前停电机 */

				Page = PAGE_MAIN;
				Page_Show();
			}
		}

		if(LedMode==2&&Page==PAGE_LED)
		{
			BlinkCnt++;

			if(BlinkCnt>=50)
			{
				BlinkCnt=0;
				BlinkPhase=!BlinkPhase;

				if(BlinkPhase)
				{
					LED1_ON();
					LED2_OFF();
				}
				else
				{
					LED1_OFF();
					LED2_ON();
				}
				LED_Show();
			}
		}
		/* ---------- LINE 页：计时 + 巡线 + 实时显示 ---------- */
		if (Page == PAGE_LINE)
		{
			uint8_t s = Track_Read();
			int8_t  err = Track_GetError();
			uint8_t n = (uint8_t)((s & 1) + ((s >> 1) & 1) + ((s >> 2) & 1)
			                    + ((s >> 3) & 1) + ((s >> 4) & 1));

			/* 巡线中：累加计时 */
			if (LineRun)
			{
				RunMs += 10;

				/* 发车 3 秒后，遇到"五路全亮"= 起跑线 → 自动停表停车 */
				if (RunMs > 3000 && n >= 5)
				{
					LineRun = 0;
					Motor_Stop();
					Buzzer_Beep(200);
				}
				else
				{
					Line_Follow();
				}
			}

			/* 显示 5 路 */
			OLED_ShowNum(3, 1, (s >> 4) & 1, 1);
			OLED_ShowNum(3, 3, (s >> 3) & 1, 1);
			OLED_ShowNum(3, 5, (s >> 2) & 1, 1);
			OLED_ShowNum(3, 7, (s >> 1) & 1, 1);
			OLED_ShowNum(3, 9,  s       & 1, 1);

			/* 显示误差 + 运行状态 */
			OLED_ShowSignedNum(4, 5, err, 2);
			OLED_ShowString(4, 13, LineRun ? "RUN" : "STP");

			/* 显示用时 */
			OLED_ShowNum(1, 10, RunMs / 1000, 3);
			OLED_ShowChar(1, 13, '.');
			OLED_ShowNum(1, 14, (RunMs / 100) % 10, 1);
		}

		Cmd_Handle();  
		Delay_ms(10);
	}
}
