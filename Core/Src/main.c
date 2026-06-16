/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "AS5600.h"
#include "foc.h"
#include "lowpass_filter.h"
#include "pid.h"
#include "inlineCurrent.h"
#include "Bsp_JY901S.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
#define PI 3.141592653589793f

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

 float Kp=0.133;
 int DIR = 1; //底座为1 ，头为1

 float motor_target0 = -0.75;
 float motor_target1 = -1.4;

 // 画圆模式参数
 uint8_t circle_mode = 0;           // 0=手动, 1=画圆
 float circle_center_theta = -0.75f; // M0 圆心 (弧度) //水平位置
 float circle_center_phi   = -1.4f;  // M1 圆心 (弧度) // 垂直位置
 float circle_amp_theta    =  0.1f;  // M0 振幅 (弧度) // 水平半径
 float circle_amp_phi      =  0.1f;  // M1 振幅 (弧度) // 垂直半径
 float circle_freq         =  0.2f;  // 圆频率 (Hz)    // 速度

 // 正弦波模式参数
 uint8_t sine_mode = 0;             // 0=关闭, 1=正弦波
 float sine_amp0    = 0.3f;         // M0 振幅 (弧度)
 float sine_amp1    = 0.3f;         // M1 振幅 (弧度)
 float sine_freq0   = 1.0f;         // M0 频率 (Hz)
 float sine_freq1   = 1.0f;         // M1 频率 (Hz)
 float sine_phase0  = 0.0f;         // M0 相位偏移 (弧度)
 float sine_phase1  = 0.0f;         // M1 相位偏移 (弧度)
 float sine_offset0 = 0.0f;         // M0 直流偏移 (弧度)
 float sine_offset1 = 0.0f;         // M1 直流偏移 (弧度)
 uint8_t sine_wave0 = 1;            // M0 波形: 0=关闭, 1=正弦波, 2=锯齿波
 uint8_t sine_wave1 = 1;            // M1 波形: 0=关闭, 1=正弦波, 2=锯齿波

 // 稳定指向模式参数
 uint8_t stab_mode = 0;             // 0=关闭, 1=锁定指向
 float stab_ref_yaw   = 0.0f;       // 锁定时的 yaw 参考 (度)
 float stab_ref_pitch = 0.0f;       // 锁定时的 pitch 参考 (度)
 float stab_ref_m0    = 0.0f;       // 锁定时 M0 角度 (rad)
 float stab_ref_m1    = 0.0f;       // 锁定时 M1 角度 (rad)
 float stab_K_yaw     = 0.8f;       // yaw 补偿增益
 float stab_K_pitch   = 0.8f;       // pitch 补偿增益

 LowPassFilter_t Gyro_Yaw_Flt;      // 陀螺仪 yaw 低通滤波
 LowPassFilter_t Gyro_Pitch_Flt;    // 陀螺仪 pitch 低通滤波

 extern float vel_M0_flit;

 extern float current_a;
 extern float current_b;
 extern float now_angle;
 extern float now_current;
 extern float  Uq;
 extern float target_vel;
 extern float now_vel;
 extern float now_angle;
 extern float I_q;
// extern float Uq;
// extern float I_q_M0_flit;
// extern float I_q;
// extern float now_current_D;
/* ADC 采样缓冲区：长度 = 通道数 × 采样点数（这里设100组，每组2个通道） */
/* 数组顺序：adc_buffer[0]=通道0(PA0)、adc_buffer[1]=通道1(PA1)、adc_buffer[2]=通道0、adc_buffer[3]=通道1... */
 uint16_t adc_buffer[200] = {0};

/* 可选：存储通道平均值，方便业务使用 */


 Sensor_AS5600_t S0;//AS5600 结构体
 Sensor_AS5600_t S1;//AS5600 结构体

 LowPassFilter_t M0_Vel_Flt; // 低通滤波结构体
 LowPassFilter_t M0_current_Flt;

 LowPassFilter_t M1_Vel_Flt; // 低通滤波结构体
 LowPassFilter_t M1_current_Flt;

 PIDController_t vel_loop_M0; // 速度环
 PIDController_t angle_loop_M0; // 角度环
 PIDController_t current_loop_M0;

 PIDController_t vel_loop_M1; // 速度环
 PIDController_t angle_loop_M1; // 角度环
 PIDController_t current_loop_M1;

 PIDController_t JY901S_loop_M0; // 速度环
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
#define LENGTH 64
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint8_t RxBuff[LENGTH];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void USART1_DMA_Receive_Float_Fixed(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
	//DWT_Init();
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  MX_TIM2_Init();
  MX_ADC1_Init();
  MX_I2C2_Init();
  MX_TIM3_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

	HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adc_buffer, 200);//ADC DMA

	HAL_Delay(1000);

  HAL_GPIO_WritePin(M1_EN_GPIO_Port, M1_EN_Pin, GPIO_PIN_SET); //使能引脚
	HAL_GPIO_WritePin(M2_EN_GPIO_Port, M2_EN_Pin, GPIO_PIN_SET); //使能引脚
//
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_3);

  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
	HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
	HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3);

	HAL_UARTEx_ReceiveToIdle_DMA(&huart1,RxBuff,LENGTH);//串口DMA

	HAL_Delay(500);

	//calibrateOffsets(); //电流偏移量

	DWT_Init(); //

  Sensor_AS5600_init(&S0,1,&hi2c1); //AS5600 初始化
  Sensor_AS5600_init(&S1,2,&hi2c2); //AS5600 初始化

	LPF_init(&M0_Vel_Flt,0.01);// 低通滤波
	LPF_init(&M1_Vel_Flt,0.01);// 低通滤波

	LPF_init(&M0_current_Flt,0.05);
	LPF_init(&M1_current_Flt,0.05);

	LPF_init(&Gyro_Yaw_Flt,   0.05);  // 陀螺仪 yaw 低通滤波
	LPF_init(&Gyro_Pitch_Flt, 0.05);  // 陀螺仪 pitch 低通滤波

	PID_init(&vel_loop_M0,0.25,1.2,0,100,1.5);//PID 速度
	PID_init(&angle_loop_M0,1.5,1,0,1000,50); // 角度
	PID_init(&current_loop_M0,5,200,0,10000,4); //电流环

	PID_init(&vel_loop_M1,0.15,1.5,0,100,1);//PID 速度
	PID_init(&angle_loop_M1,1.5,0,0,1000,50); // 角度
	PID_init(&current_loop_M1,5,200,0,10000,4); //电流环


  PID_init(&JY901S_loop_M0,0.51,1,0,100,100);//PID 


	calibrate_zero_electric_angle(&S0,&S1);//零点
	
  JY901S_Init();  // JY901S 串口DMA接收初始化
	

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
 while (1)
  {

    // 稳定指向模式: 根据陀螺仪偏差补偿电机角度
    if (stab_mode) {
        float yaw_f   = LowPassFilter_operator(&Gyro_Yaw_Flt,   jy901s.yaw);
        float pitch_f = LowPassFilter_operator(&Gyro_Pitch_Flt, jy901s.pitch);
			 
        float pitch_err = pitch_f - stab_ref_pitch;
			  float yaw_err = yaw_f - stab_ref_yaw;
        motor_target0 = stab_ref_m0 - DFOC_M0_setJY901s(&JY901S_loop_M0,stab_ref_yaw,yaw_f);
			    //motor_target0 = stab_ref_m0 + stab_K_yaw*(yaw_err * PI /180);
				  printf("target0=%.2f,motor_target0 =%.2f,yaw=%.2f,PID JY901s == %f,stab_ref_yaw ==%f\r\n",
			                    Sensor_AS5600_getAngle(&S0),
			                    motor_target0,jy901s.yaw,
			                    DFOC_M0_setJY901s(&JY901S_loop_M0,stab_ref_yaw,yaw_f),
			                    stab_ref_yaw);
         motor_target1 = stab_ref_m1 + stab_K_pitch*(pitch_err * PI /180);
    }
    else if (sine_mode) {
        float t_sec = HAL_GetTick() / 1000.0f;

        // --- M0 波形 ---
        if (sine_wave0 == 0) {
            motor_target0 = sine_offset0;                          // 关闭: 固定在偏移位置
        } else if (sine_wave0 == 2) {
            float period = 1.0f / sine_freq0;
            float t_in_period = fmodf(t_sec, period);
            float saw = -sine_amp0 + 2.0f * sine_amp0 * (t_in_period / period);
            motor_target0 = sine_offset0 + saw;                   // 锯齿波扫描
        } else {
            motor_target0 = sine_offset0 + sine_amp0 * sinf(2.0f * PI * sine_freq0 * t_sec + sine_phase0);
        }

        // --- M1 波形 ---
        if (sine_wave1 == 0) {
            motor_target1 = sine_offset1;                          // 关闭: 固定在偏移位置
        } else if (sine_wave1 == 2) {
            float period = 1.0f / sine_freq1;
            float t_in_period = fmodf(t_sec, period);
            float saw = -sine_amp1 + 2.0f * sine_amp1 * (t_in_period / period);
            motor_target1 = sine_offset1 + saw;                   // 锯齿波扫描
        } else {
            motor_target1 = sine_offset1 + sine_amp1 * sinf(2.0f * PI * sine_freq1 * t_sec + sine_phase1);
        }
    }
    // 画圆模式: 根据时间生成正弦/余弦目标角度
    else if (circle_mode) {
        float t_sec = HAL_GetTick() / 1000.0f;
        float phase = 2.0f * PI * circle_freq * t_sec;
        motor_target0 = circle_center_theta + circle_amp_theta * cosf(phase);
        motor_target1 = circle_center_phi   + circle_amp_phi   * sinf(phase);
    }
 //   HAL_Delay(1);
    Sensor_AS5600_update(&S0);
    Sensor_AS5600_update(&S1);

			DFOC_M0_set_Velocity_Angle(
			&S0,
			&M0_Vel_Flt,
			&angle_loop_M0,
			&vel_loop_M0,
			motor_target0
   );

			DFOC_M1_set_Velocity_Angle(
			&S1,
			&M1_Vel_Flt,
			&angle_loop_M1,
			&vel_loop_M1,
			motor_target1
   );
		
		
			
		
		
    printf("%.2f,%.2f,%.2f,%.2f\r\n",Sensor_AS5600_getAngle(&S0),
    Sensor_AS5600_getAngle(&S1),motor_target0,motor_target1);
//  
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */


void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance == USART2) {
    JY901S_Parse(jy901s_rx_buf, Size);
    HAL_UARTEx_ReceiveToIdle_DMA(&huart2, jy901s_rx_buf, JY901S_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
  }
  else if(huart -> Instance == USART1)
	{
		//printf("\r\nread DMA :%d zijie data: \r\n",Size);

    //HAL_UART_Transmit_DMA(huart,RxBuff,Size);

    // 正弦波命令: "S,1" 开启, "S,0" 关闭
    if (RxBuff[0] == 'S') {
        int enable;
        sscanf((char*)RxBuff, "S,%d", &enable);
        sine_mode = enable;
        if (enable) circle_mode = 0;
    }
    // 正弦波参数: "W,amp0,amp1,freq0,freq1,phase0,phase1,offset0,offset1,wave0,wave1"
    //             wave: 0=关闭, 1=正弦波, 2=锯齿波
    else if (RxBuff[0] == 'W') {
        int w0 = 1, w1 = 1;
        sscanf((char*)RxBuff, "W,%f,%f,%f,%f,%f,%f,%f,%f,%d,%d",
               &sine_amp0, &sine_amp1, &sine_freq0, &sine_freq1,
               &sine_phase0, &sine_phase1, &sine_offset0, &sine_offset1,
               &w0, &w1);
        sine_wave0 = (uint8_t)w0;
        sine_wave1 = (uint8_t)w1;
        sine_mode = 1;
        circle_mode = 0;

    }
    // 画圆命令: "C,1" 开启, "C,0" 关闭
    else if (RxBuff[0] == 'C') {
        int enable;
        sscanf((char*)RxBuff, "C,%d", &enable);
        circle_mode = enable;
     }
    // 画圆参数: "P,ct,cp,at,ap,f" (圆心θ,圆心φ,振幅θ,振幅φ,频率Hz)
    else if (RxBuff[0] == 'P') {
        sscanf((char*)RxBuff, "P,%f,%f,%f",
               &circle_amp_theta, &circle_amp_phi, &circle_freq);
				circle_center_theta	= motor_target0;
				circle_center_phi   = motor_target1;

				circle_mode = 1;
        sine_mode = 0;
    }
    // 稳定指向: "G,1" 锁定, "G,0" 关闭, "G,1,ky,kp" 锁定并设增益
    else if (RxBuff[0] == 'G') {
        int enable = 0;
        float ky = stab_K_yaw, kp = stab_K_pitch;
        int n = sscanf((char*)RxBuff, "G,%d,%f,%f", &enable, &ky, &kp);
        if (n >= 1 && enable) {
            if (n >= 3) {
                stab_K_yaw   = ky;
                stab_K_pitch = kp;
            }
            stab_ref_yaw   = jy901s.yaw;
            stab_ref_pitch = jy901s.pitch;
            stab_ref_m0    = Sensor_AS5600_getAngle(&S0);
            stab_ref_m1    = Sensor_AS5600_getAngle(&S1);
            stab_mode = 1;
            sine_mode = 0;
            circle_mode = 0;
														
//						PID_init(&vel_loop_M0,0.15,1,0,100,0.5);//PID 速度
//						PID_init(&angle_loop_M0,0.5,1,0,1000,10); // 角度
					  PID_init(&vel_loop_M0,0.25,1.5,0,100,0.8);//PID 速度
	          PID_init(&angle_loop_M0,1,0,0,1000,50); // 角度
//				
						PID_init(&vel_loop_M1,0.15,0.15,0,100,1);//PID 速度
						PID_init(&angle_loop_M1,1,0,0,1000,50); // 角度
        } else {
            stab_mode = 0;
        }
    }
    // 稳定增益: "K,ky,kp" (运行时单独调整)
    else if (RxBuff[0] == 'K') {
        sscanf((char*)RxBuff, "K,%f,%f", &stab_K_yaw, &stab_K_pitch);
    }
    // 手动角度: "angle0,angle1"
    else {
        sscanf((char*)RxBuff,"%f,%f",&motor_target0,&motor_target1);
        circle_mode = 0;  // 手动发角度时退出画圆模式
        sine_mode = 0;    // 也退出正弦波模式
        stab_mode  = 0;
    }

    HAL_UARTEx_ReceiveToIdle_DMA(&huart1,RxBuff,LENGTH);
	}
}




/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
