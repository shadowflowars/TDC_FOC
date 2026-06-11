#include "AS5600.h"
#include <math.h>

// 常量定义
#define AS5600_CPR      4096.0f     // AS5600 12位分辨率（每圈计数）
#define RAD_2PI         6.283185307f  // 2PI
#define PI              3.141592653589793f

/**
 * @brief 初始化DWT定时器（用于微秒级高精度计时）
 * 
 * DWT（Data Watchpoint and Trace）是Cortex-M内核的调试单元
 * 包含一个32位循环计数器，每个时钟周期递增
 */
void DWT_Init(void) {
    // 使能DWT调试单元
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    // 清零循环计数器
    DWT->CYCCNT = 0;
    // 使能循环计数器
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/**
 * @brief 获取当前微秒时间
 * @return 当前时间（微秒）
 * 
 * 基于DWT循环计数器实现，精度为1个时钟周期
 * 对于168MHz的STM32F407，1微秒 = 168个时钟周期
 */
uint32_t micros(void) {
    return (uint32_t)(DWT->CYCCNT / (SystemCoreClock / 1000000U));
}

/**
 * @brief 写入单个寄存器
 * @param reg 寄存器地址
 * @param value 写入值
 * @return HAL状态
 */
static unsigned char write_reg(unsigned char reg, unsigned char value) {
    return HAL_I2C_Mem_Write(&hi2c1, Slave_Addr, reg, I2C_MEMADD_SIZE_8BIT, &value, 1, 50);
}

/**
 * @brief 写入多个寄存器
 * @param reg 起始寄存器地址
 * @param value 数据缓冲区
 * @param len 数据长度
 * @return HAL状态
 */
static unsigned char write_regs(unsigned char reg, unsigned char *value, unsigned char len) {
    return HAL_I2C_Mem_Write(&hi2c1, Slave_Addr, reg, I2C_MEMADD_SIZE_8BIT, value, len, 50);
}

/**
 * @brief 读取多个寄存器
 * @param i2c_handle I2C句柄
 * @param reg 起始寄存器地址
 * @param buf 数据缓冲区
 * @param len 读取长度
 * @return HAL状态
 */
static unsigned char read_reg(I2C_HandleTypeDef* i2c_handle, unsigned char reg, unsigned char* buf, unsigned short len) {
    return HAL_I2C_Mem_Read(i2c_handle, Slave_Addr, reg, I2C_MEMADD_SIZE_8BIT, buf, len, 50);
}

/**
 * @brief 初始化AS5600传感器
 * @param sensor 传感器结构体指针
 * @param Mot_Num 电机编号
 * @param i2c_handle I2C句柄
 */
void Sensor_AS5600_init(Sensor_AS5600_t* sensor, int Mot_Num, I2C_HandleTypeDef* i2c_handle) {
    sensor->Mot_Num = Mot_Num;
    sensor->i2c_handle = i2c_handle;
    sensor->angle_prev = 0.0f;
    sensor->angle_prev_ts = 0;      // 修复：使用整数0而不是0.0f
    sensor->vel_angle_prev = 0.0f;
    sensor->vel_angle_prev_ts = 0;  // 修复：使用整数0而不是0.0f
    sensor->full_rotations = 0;
    sensor->vel_full_rotations = 0;
}

/**
 * @brief 获取AS5600原始角度
 * @param sensor 传感器结构体指针
 * @return 原始角度（弧度），范围0~2PI
 * 
 * 从AS5600读取12位原始角度值，转换为弧度
 */
double Sensor_AS5600_getSensorAngle(Sensor_AS5600_t* sensor) {
    uint8_t temp[2] = {0};
    read_reg(sensor->i2c_handle, Angle_Hight_Register_Addr, temp, 2);

    // 合并高低字节，AS5600返回12位角度值（0~4095）
    int16_t in_angle = ((int16_t)temp[0] << 8) | temp[1];
    
    // 转换为弧度（0~2PI）
    float angle_rad = (float)in_angle * RAD_2PI / AS5600_CPR;

    return angle_rad;
}

/**
 * @brief 更新传感器角度数据（处理圈数累加）
 * @param sensor 传感器结构体指针
 * 
 * 检测角度跳变（超过0.8*2PI），判断是否跨圈
 * 当角度从接近2PI跳到接近0时，说明正向转了一圈
 * 当角度从接近0跳到接近2PI时，说明反向转了一圈
 */
void Sensor_AS5600_update(Sensor_AS5600_t* sensor) {
    // 先获取时间戳，确保时间测量的准确性
    uint32_t now_ts = micros();
    
    // 获取当前角度
    float val = Sensor_AS5600_getSensorAngle(sensor);
    
    // 计算角度变化量
    float d_angle = val - sensor->angle_prev;
    
    // 检测圈数变化（角度跳变超过0.8*2PI认为是跨圈）
    if (fabs(d_angle) > (0.8f * RAD_2PI)) {
        // 正向跨越（从大角度跳到小角度）：d_angle < 0，圈数+1
        // 反向跨越（从小角度跳到大角度）：d_angle > 0，圈数-1
        sensor->full_rotations += (d_angle > 0) ? -1 : 1;
    }
    
    // 更新状态
    sensor->angle_prev = val;
    sensor->angle_prev_ts = now_ts;
}

/**
 * @brief 获取总角度（累计圈数的总角度）
 * @param sensor 传感器结构体指针
 * @return 总角度（弧度），范围无限制
 */
float Sensor_AS5600_getAngle(Sensor_AS5600_t* sensor) {
    return (float)sensor->full_rotations * RAD_2PI + sensor->angle_prev;
}

/**
 * @brief 获取机械角度（单圈角度）
 * @param sensor 传感器结构体指针
 * @return 机械角度（弧度），范围0~2PI
 */
float Sensor_AS5600_getMechanicalAngle(Sensor_AS5600_t* sensor) {
    return sensor->angle_prev;
}

/**
 * @brief 获取当前角速度
 * @param sensor 传感器结构体指针
 * @return 角速度（rad/s），正值表示正向旋转，负值表示反向旋转
 * 
 * 通过两次角度测量的差值计算角速度
 * 使用时间戳确保计算的准确性
 */
float Sensor_AS5600_getVelocity(Sensor_AS5600_t* sensor) {
    // 计算时间间隔（秒）
    float Ts = (float)(sensor->angle_prev_ts - sensor->vel_angle_prev_ts) * 1e-6f;
    
    // 时间异常处理
    if (Ts <= 0.0f) {
        Ts = 1e-3f;
    }
    
    // 计算角度变化量（包括圈数变化）
    float angle_diff = (float)(sensor->full_rotations - sensor->vel_full_rotations) * RAD_2PI 
                     + (sensor->angle_prev - sensor->vel_angle_prev);
    
    // 计算角速度
    float vel = angle_diff / Ts;
    
    // 更新速度计算的状态变量
    sensor->vel_angle_prev = sensor->angle_prev;
    sensor->vel_full_rotations = sensor->full_rotations;
    sensor->vel_angle_prev_ts = sensor->angle_prev_ts;
    
    return vel;
}
