#ifndef LOWPASS_FILTER_H
#define LOWPASS_FILTER_H

#include <stdint.h>
#include "main.h"
#include "stdio.h"
#include <math.h>
#include "tim.h"
#include "AS5600.h"
//#include "foc.h"

typedef struct LowPassFilter {
    float Tf;                  /* 时间常数：滤波强度参数，越大越平滑但响应越慢 */
    uint32_t timestamp_prev;  /* 上次执行时间戳（微秒），用于计算 dt */
    float y_prev;             /* 上一次滤波输出值，用于递推计算 */
} LowPassFilter_t;


void LPF_init(LowPassFilter_t* lpf, float Tf);

float LowPassFilter_operator(LowPassFilter_t* lpf,float x);



#endif


