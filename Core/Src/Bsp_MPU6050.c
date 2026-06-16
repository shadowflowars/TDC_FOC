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
#include "Bsp_MPU6050.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure GPIO                                                             */
/*----------------------------------------------------------------------------*/
/* USER CODE BEGIN 1 */
int16_t Accel_X_RAW, Accel_Y_RAW, Accel_Z_RAW;
int16_t Gyro_X_RAW, Gyro_Y_RAW, Gyro_Z_RAW;
int16_t Temp_RAW;
// ���ٶȼ�
float Ax=0.0,Ay=0.0,Az=0.0;
// ������
float Gx=0.0,Gy=0.0,Gz=0.0;
// �¶�
float Temperature=0.0;
// ŷ����
float pitch_acc=0.0;
float roll_acc=0.0;
/* USER CODE END 1 */
/* ��ʼ�� MPU6050 */
HAL_StatusTypeDef MPU6050_Init(void) {
    uint8_t check, data;
    HAL_StatusTypeDef res;
    // 1. ��ȡ WHO_AM_I �Ĵ���������豸ID�Ƿ���ȷ (0x68)
    res = HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, WHO_AM_I_REG, 1, &check, 1, 100);
    if(res != HAL_OK || check != 0x68) {
			return HAL_ERROR;  // ͨ��ʧ�ܻ�ID����
    }
    // 2. ������ߣ��� PWR_MGMT_1 �Ĵ���д0
    data = 0x00;
    HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, PWR_MGMT_1_REG, 1, &data, 1, 100);
    HAL_Delay(10);  // С�ӳ٣��ȴ�оƬ�����ȶ�
    // 3. ���ò����ʷ�Ƶ�� SMPLRT_DIV (�������ó�7���1kHz������)
    data = 0x07;
    HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, SMPLRT_DIV_REG, 1, &data, 1, 100);
    // 4. ����DLPF����CONFIG�Ĵ������������ֵ�ͨ�˲��� (����0x03,Accel����44Hz)
    data = 0x03;
    HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, CONFIG_REG, 1, &data, 1, 100);
    // 5. ���������������̷�Χ ��250��/s (0x00) �ͼ��ٶȼ������̷�Χ ��2g (0x00)
    data = 0x00;
    HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, GYRO_CONFIG_REG, 1, &data, 1, 100);
    data = 0x00;
    HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, ACCEL_CONFIG_REG, 1, &data, 1, 100);
    return HAL_OK;
}

// ��ȡ���ٶȼ�����ԭʼ����
void MPU6050_Read_Accel(void) {
	uint8_t buf[6];
	HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, 0x3B, 1, buf, 6, 100);
	// ƴ�Ӹߵ��ֽ�Ϊ 16 λ�з���ֵ
	Accel_X_RAW = (int16_t)(buf[0] << 8 | buf[1]);
	Accel_Y_RAW = (int16_t)(buf[2] << 8 | buf[3]);
	Accel_Z_RAW = (int16_t)(buf[4] << 8 | buf[5]);
}
// ��ȡ����������ԭʼ����
void MPU6050_Read_Gyro(void) {
	uint8_t buf[6];
	HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, 0x43, 1, buf, 6, 100);
	Gyro_X_RAW = (int16_t)(buf[0] << 8 | buf[1]);
	Gyro_Y_RAW = (int16_t)(buf[2] << 8 | buf[3]);
	Gyro_Z_RAW = (int16_t)(buf[4] << 8 | buf[5]);
}
// ��ȡ�¶�ԭʼ����
void MPU6050_Read_Temp(void) {
	uint8_t buf[2];
	HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, 0x41, 1, buf, 2, 100);
	Temp_RAW = (int16_t)(buf[0] << 8 | buf[1]);
}

/* ��ȡ���д��������� */
void MPU6050_Read_All(void) {
	uint8_t buf[14];
	// һ���Զ�ȡ ���ٶ�(6)+�¶�(2)+������(6) ��14�ֽ�
	HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, 0x3B, 1, buf, 14, 100);
	// ���ٶ�
	Accel_X_RAW = (int16_t)(buf[0] << 8 | buf[1]);
	Accel_Y_RAW = (int16_t)(buf[2] << 8 | buf[3]);
	Accel_Z_RAW = (int16_t)(buf[4] << 8 | buf[5]);
	// �¶�
	Temp_RAW   = (int16_t)(buf[6] << 8 | buf[7]);
	// ������
	Gyro_X_RAW = (int16_t)(buf[8] << 8 | buf[9]);
	Gyro_Y_RAW = (int16_t)(buf[10] << 8 | buf[11]);
	Gyro_Z_RAW = (int16_t)(buf[12] << 8 | buf[13]);
	// ת��Ϊ������
	Ax = Accel_X_RAW / 16384.0f;
	Ay = Accel_Y_RAW / 16384.0f;
	Az = Accel_Z_RAW / 16384.0f;
	Gx = Gyro_X_RAW / 131.0f;
	Gy = Gyro_Y_RAW / 131.0f;
	Gz = Gyro_Z_RAW / 131.0f;
	Temperature = Temp_RAW / 340.0f + 36.53f;
	
	pitch_acc = atan2((double)Accel_X_RAW, sqrt(Accel_Y_RAW*(double)Accel_Y_RAW + Accel_Z_RAW*(double)Accel_Z_RAW)) * (180.0/M_PI);
	roll_acc  = atan2((double)Accel_Y_RAW, (double)Accel_Z_RAW) * (180.0/M_PI);
}
