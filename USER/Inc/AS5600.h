#ifndef __AS5600_H
#define __AS5600_H

#include "main.h"
#include "i2c.h"

// AS5600 I2C设备地址（7位地址左移1位）
#define Slave_Addr                  0x36 << 1

// AS5600 角度寄存器地址（高字节）
#define Angle_Hight_Register_Addr   0x0C

/**
 * @brief AS5600磁编码器传感器结构体
 * 用于存储传感器状态和测量数据
 */
typedef struct Sensor_AS5600 {
    int Mot_Num;                    // 电机编号
    float angle_prev;               // 上一次角度值（机械角度，0~2PI）
    uint32_t angle_prev_ts;         // 上一次角度测量时间戳（微秒）
    float vel_angle_prev;           // 上一次速度计算时的角度值
    uint32_t vel_angle_prev_ts;     // 上一次速度计算时的时间戳
    int32_t full_rotations;         // 完整旋转圈数（用于多圈角度累计）
    int32_t vel_full_rotations;     // 速度计算时的完整旋转圈数
    I2C_HandleTypeDef* i2c_handle;  // I2C句柄
	  float zero_electric_angle;
} Sensor_AS5600_t;

/**
 * @brief 初始化DWT定时器（用于微秒级计时）
 */
void DWT_Init(void);

/**
 * @brief 获取当前微秒时间
 * @return 当前时间（微秒）
 */
uint32_t micros(void);

/**
 * @brief 初始化AS5600传感器
 * @param sensor 传感器结构体指针
 * @param Mot_Num 电机编号
 * @param i2c_handle I2C句柄
 */
void Sensor_AS5600_init(Sensor_AS5600_t* sensor, int Mot_Num, I2C_HandleTypeDef* i2c_handle);

/**
 * @brief 更新传感器角度数据（处理圈数累加）
 * @param sensor 传感器结构体指针
 * 
 * 该函数应该在每次需要获取最新角度时调用
 * 会自动检测圈数变化并更新累计角度
 */
void Sensor_AS5600_update(Sensor_AS5600_t* sensor);

/**
 * @brief 获取当前总角度（累计圈数的总角度）
 * @param sensor 传感器结构体指针
 * @return 总角度（弧度），范围无限制
 */
float Sensor_AS5600_getAngle(Sensor_AS5600_t* sensor);

/**
 * @brief 获取当前速度
 * @param sensor 传感器结构体指针
 * @return 角速度（rad/s）
 */
float Sensor_AS5600_getVelocity(Sensor_AS5600_t* sensor);

/**
 * @brief 获取机械角度（单圈角度）
 * @param sensor 传感器结构体指针
 * @return 机械角度（弧度），范围0~2PI
 */
float Sensor_AS5600_getMechanicalAngle(Sensor_AS5600_t* sensor);

/**
 * @brief 获取传感器原始角度
 * @param sensor 传感器结构体指针
 * @return 原始角度（弧度），范围0~2PI
 */
double Sensor_AS5600_getSensorAngle(Sensor_AS5600_t* sensor);

#endif
