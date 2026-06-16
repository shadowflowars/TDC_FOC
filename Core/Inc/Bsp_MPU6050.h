/**
  ******************************************************************************
  * @file    MPU6050.c
  * @brief   This file provides code for the configuration
  *          of all used MPU6050 pins.
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2021 SMK.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by SMK under BSD 3-Clause license,
  * the "License"; You may not use this file except in compliance with the
  * License. You may obtain a copy of the License at:
  *                        opensource.org/licenses/BSD-3-Clause
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#ifndef __BSP_MPU6050_H
#define __BSP_MPU6050_H
/* Includes ------------------------------------------------------------------*/
#include "main.h"	

/* USER CODE BEGIN Includes */
#include "i2c.h"
#include "math.h"
#include "stdio.h"

/* USER CODE END Includes */

/* USER CODE BEGIN Private defines */
/* MPU6050 I2C�豸��ַ���� */
#define MPU6050_ADDR    	0xD0		// ��AD0�ӵأ�7λ��ַ0x68������1λ�õ�8λ��ַ0xD0
#define WHO_AM_I_REG    	0x75        // WHO_AM_I�Ĵ�����ַ��Ĭ��ֵ0x68
#define PWR_MGMT_1_REG  	0x6B        // ��Դ�����Ĵ���1
#define SMPLRT_DIV_REG  	0x19        // �����ʷ�Ƶ�Ĵ���
#define CONFIG_REG      	0x1A        // ���üĴ�������DLPF���ã�
#define GYRO_CONFIG_REG 	0x1B        // ���������üĴ���
#define ACCEL_CONFIG_REG 	0x1C       	// ���ٶȼ����üĴ���
#define M_PI       3.14159265358979323846
/* USER CODE END Private defines */

HAL_StatusTypeDef MPU6050_Init(void);
void MPU6050_Read_All(void);

/* USER CODE BEGIN Prototypes */
extern int16_t Accel_X_RAW, Accel_Y_RAW, Accel_Z_RAW;
extern int16_t Gyro_X_RAW, Gyro_Y_RAW, Gyro_Z_RAW;
extern int16_t Temp_RAW;
extern float Ax,Ay,Az;
extern float Gx,Gy,Gz;
extern float Temperature;
extern float pitch_acc;
extern float roll_acc;
/* USER CODE END Prototypes */
#endif /*__ MPU6050_H__ */

/************************ (C) COPYRIGHT SMK *****END OF FILE****/
