#ifndef __PID_H
#define __PID_H

#include "main.h"
#include "stdio.h"
#include <math.h>
#include "tim.h"
#include "AS5600.h"
//#include "foc.h"

typedef struct PIDComtroller{
	float P;
	float I;
	float D;
	float output_ramp;// 输出变化率限制
	
	
	float limit;        // 输出限幅
	float error_prev;   // 上一时刻误差
	float output_prev;  // 上一时刻输出
	float integral_prev;// 上一时刻积分值
	uint32_t timestamp_prev; // 上一时刻时间戳
} PIDController_t;


void PID_init(PIDController_t* pid, float P, float I, float D, float ramp, float limit);

float PIDcontroller_operator(PIDController_t* pid,float error);

#endif
