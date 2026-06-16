#ifndef __FOC_H
#define __FOC_H

#include "main.h"
#include "stdio.h"
#include <math.h>
#include "tim.h"
#include "AS5600.h"
#include "lowpass_filter.h"
#include "pid.h"

/**
 * @brief 角度归一化
 * @param angle 输入角度（弧度）
 * @return 归一化后的角度（0~2PI）
 */
float _normalizeAngle(float angle);

/**
 * @brief 浮点数限幅
 * @param x 输入值
 * @param min 最小值
 * @param max 最大值
 * @return 限幅后的值
 */
float constrain_f(float x, float min, float max);

/**
 * @brief 计算电角度
 * @param sensor 传感器结构体指针
 * @return 电角度（弧度，0~2PI）
 */
float _electricalAngle(Sensor_AS5600_t* sensor);

/**
 * @brief 设置PWM输出
 * @param Ua A相电压
 * @param Ub B相电压
 * @param Uc C相电压
 */
void setPwm(float Ua, float Ub, float Uc);

/**
 * @brief 设置转矩（FOC核心函数）
 * @param Uq q轴电压（转矩分量）
 * @param Ud d轴电压（磁通分量，通常为0）
 * @param angle_el 电角度
 * @param sensor 传感器结构体指针
 */
void setTorque(float Uq, float Ud, float angle_el, Sensor_AS5600_t* sensor);

/**
 * @brief 校准零电角度
 * @param sensor 传感器结构体指针
 * @return 校准得到的零电角度
 */
void calibrate_zero_electric_angle(Sensor_AS5600_t* sensor0,Sensor_AS5600_t* sensor1);

/**
 * @brief 获取滤波后的速度
 * @param sensor 传感器结构体指针
 * @param M0_Vel_Flt 低通滤波器结构体指针
 * @return 滤波后的角速度（rad/s）
 */
float DFOC_M0_Velocity(Sensor_AS5600_t* sensor, LowPassFilter_t* M0_Vel_Flt);

/**
 * @brief 角度环+速度环双闭环控制
 * @param sensor 传感器结构体指针
 * @param M0_Vel_Flt 速度滤波器结构体指针
 * @param angle_loop_M0 角度环PID控制器
 * @param vel_loop_M0 速度环PID控制器
 * @param Target 目标角度（弧度）
 */
void DFOC_M0_set_Velocity_Angle(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Vel_Flt,
    PIDController_t* angle_loop_M0,
    PIDController_t* vel_loop_M0,
    float Target
);
		
void DFOC_M1_set_Velocity_Angle(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M1_Vel_Flt,
    PIDController_t* angle_loop_M1,
    PIDController_t* vel_loop_M1,
    float Target
) ;

		
/**
 * @brief 速度闭环控制
 * @param Target 目标速度（弧度/秒）
 * 
 * 使用串口设置的目标值进行速度闭环
 */		
void DFOC_M0_setVelocity(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Vel_Flt,
    PIDController_t* vel_loop_M0,
    float Target
);


/**
 * @brief 电流闭环控制
 * @param Target 目标速度（弧度/秒）
 * 
 * 使用串口设置的目标值进行速度闭环
 */		
		
void DFOC_M0_setUq(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Current_Flt,
    PIDController_t* current_loop_M0,
    float Target
);
		
void DFOC_M0_set_Force_Angle(   //力矩闭环
	  float Target,
		Sensor_AS5600_t* sensor,
		PIDController_t* angle_loop_M0
);
		
		
/**
 * @brief 角度+速度+电流闭环控制
 * @param Target 目标角度（弧度）
 * 
 * 使用串口设置的目标值进行速度闭环
 */		
				
void DFOC_M0_set_Velocity_Angle_Current(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Vel_Flt,
    LowPassFilter_t* M0_Current_Flt,
    PIDController_t* angle_loop_M0,
    PIDController_t* vel_loop_M0,
    PIDController_t* current_loop_M0,
    float Target
);
		
float DFOC_M0_setJY901s(
    PIDController_t* JY901S_loop_M0,
    float Target,		
		float now_vel);

#endif
