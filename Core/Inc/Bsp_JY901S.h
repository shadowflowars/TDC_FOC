#ifndef __BSP_JY901S_H
#define __BSP_JY901S_H

#include "main.h"

#define JY901S_RX_BUF_SIZE  256

typedef struct {
    float roll;   // X 轴角度 (度)
    float pitch;  // Y 轴角度 (度)
    float yaw;    // Z 轴角度 (度)
    uint8_t data_ready;  // 有新数据标志
} JY901S_Data_t;

extern JY901S_Data_t jy901s;
extern uint8_t jy901s_rx_buf[JY901S_RX_BUF_SIZE];

void JY901S_Init(void);
void JY901S_Parse(uint8_t *data, uint16_t len);

#endif
