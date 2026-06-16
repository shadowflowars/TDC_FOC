#include "foc.h"


#define PI 3.141592653589793f 

#define _1_SQRT3 0.57735026919f       // 1/√3
#define _2_SQRT3 1.15470053838f 

float shaft_angle = 0.0f;
uint32_t open_loop_timestamp = 0;
float voltage_power_supply=12.6; // 母线总电压
float voltage_limit=10;        // 限幅电压
const int pole_pairs = 7;

extern int DIR;
extern  Sensor_AS5600_t S0;



/**
 * @brief 角度归一化到0~2PI范围
 * @param angle 输入角度（弧度）
 * @return 归一化后的角度（0~2PI）
 */
float _normalizeAngle(float angle){
	float a = fmodf(angle,2.0f * PI);
	return a >= 0 ? a : (a + 2.0f * PI);
}





/**
 * @brief 浮点数限幅函数
 * @param x 输入值
 * @param min 最小值
 * @param max 最大值
 * @return 限幅后的值
 */
float constrain_f(float x,float min,float max){
	
	if(x>max)return max;
	if(x<min)return min;
	return x;
	
}


/**
 * @brief 计算电角度
 *        电角度 = 机械角度 * 极对数 - 零电角度偏移
 * @param sensor 传感器结构体指针
 * @return 电角度（弧度，0~2PI）
 */
float _electricalAngle(Sensor_AS5600_t* sensor)
{
    return _normalizeAngle((float)(DIR * pole_pairs) * Sensor_AS5600_getMechanicalAngle(sensor) - sensor->zero_electric_angle );
}



/**
 * @brief 设置PWM输出
 *        将相电压转换为PWM占空比并输出到定时器
 * @param Ua A相电压（V）
 * @param Ub B相电压（V）
 * @param Uc C相电压（V）
 * 
 * 注意：此函数实现SVPWM调制，相电压范围应为0~voltage_power_supply
 */
void setPwm0(float Ua,float Ub,float Uc)
{
	 //电压限幅 
		Ua = constrain_f(Ua,0.0f,voltage_limit);
	  Ub = constrain_f(Ub,0.0f,voltage_limit);
	  Uc = constrain_f(Uc,0.0f,voltage_limit);
	
	 // 电压转【0，1】占空比
	 	float dc_a = constrain_f( Ua / voltage_power_supply ,0.0f ,1.0f);
		float dc_b = constrain_f( Ub / voltage_power_supply ,0.0f ,1.0f);
		float dc_c = constrain_f( Uc / voltage_power_supply ,0.0f ,1.0f);
	
	  //ARR = PWM_MAX_CNT
		const uint32_t PWM_MAX_CNT = __HAL_TIM_GET_AUTORELOAD(&htim2);
		
	  //设置占空比的值
		uint32_t cmp_a = (uint32_t)(dc_a * PWM_MAX_CNT);
		uint32_t cmp_b = (uint32_t)(dc_b * PWM_MAX_CNT);
		uint32_t cmp_c = (uint32_t)(dc_c * PWM_MAX_CNT);
	
		// 写入比较寄存器
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,cmp_a);
	  __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_2,cmp_b);
	  __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_3,cmp_c);
		
}



void setPwm1(float Ua,float Ub,float Uc)
{
	 //电压限幅 
		Ua = constrain_f(Ua,0.0f,voltage_limit);
	  Ub = constrain_f(Ub,0.0f,voltage_limit);
	  Uc = constrain_f(Uc,0.0f,voltage_limit);
	
	 // 电压转【0，1】占空比
	 	float dc_a = constrain_f( Ua / voltage_power_supply ,0.0f ,1.0f);
		float dc_b = constrain_f( Ub / voltage_power_supply ,0.0f ,1.0f);
		float dc_c = constrain_f( Uc / voltage_power_supply ,0.0f ,1.0f);
	
	  //ARR = PWM_MAX_CNT
		const uint32_t PWM_MAX_CNT = __HAL_TIM_GET_AUTORELOAD(&htim3);
		
	  //设置占空比的值
		uint32_t cmp_a = (uint32_t)(dc_a * PWM_MAX_CNT);
		uint32_t cmp_b = (uint32_t)(dc_b * PWM_MAX_CNT);
		uint32_t cmp_c = (uint32_t)(dc_c * PWM_MAX_CNT);
	
		// 写入比较寄存器
		__HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_1,cmp_a);
	  __HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_2,cmp_b);
	  __HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_3,cmp_c);
		
}



/**
 * @brief 设置转矩（FOC核心函数）
 *        实现Park逆变换和Clarke逆变换，生成三相电压
 * @param Uq q轴电压（转矩分量，V）
 * @param Ud d轴电压（磁通分量，通常为0，V）
 * @param angle_el 电角度（弧度）
 * @param sensor 传感器结构体指针
 * 
 * 变换流程：
 * 1. Park逆变换：(Uq, Ud) -> (ualpha, ubeta)
 * 2. Clarke逆变换：(ualpha, ubeta) -> (Ua, Ub, Uc)
 */
void setTorque_M0 (float Uq,float Ud,float angle_el,Sensor_AS5600_t* sensor)
{
	
//	Sensor_AS5600_update(sensor);
	
	angle_el = _normalizeAngle(angle_el);
	
	//帕克逆变换
	float ualpha = -Uq * sin(angle_el);
	float ubeta = Uq * cos(angle_el);
	
	//克拉克逆变换
	float Ua = ualpha + voltage_power_supply/2;
	float Ub = (sqrt(3) * ubeta -  ualpha)/2 + voltage_power_supply/2;
	float Uc = (-ualpha - sqrt(3) * ubeta)/2 + voltage_power_supply/2;
	
	//输出PWM
	setPwm0(Ua,Ub,Uc);
	
	
}

void setTorque_M1(float Uq,float Ud,float angle_el,Sensor_AS5600_t* sensor)
{
	
//	Sensor_AS5600_update(sensor);
	
	angle_el = _normalizeAngle(angle_el);
	
	//帕克逆变换
	float ualpha = -Uq * sin(angle_el);
	float ubeta = Uq * cos(angle_el);
	
	//克拉克逆变换
	float Ua = ualpha + voltage_power_supply/2;
	float Ub = (sqrt(3) * ubeta -  ualpha)/2 + voltage_power_supply/2;
	float Uc = (-ualpha - sqrt(3) * ubeta)/2 + voltage_power_supply/2;
	
	//输出PWM
	setPwm1(Ua,Ub,Uc);
	
	
}


extern float current_a;
extern float current_b;
float I_q;
//克拉克变换和帕克变换
float cal_Iq_Id(float angle_el)
{
	float I_alpha = current_a;
  float I_beta = _1_SQRT3 * current_a + _2_SQRT3 * current_b;
	
  float ct = cos(angle_el);
  float st = sin(angle_el);	

  I_q = I_beta * ct - I_alpha * st;

  return I_q;	
}



// 零点校准函数
 void calibrate_zero_electric_angle(Sensor_AS5600_t* sensor0,Sensor_AS5600_t* sensor1)
{
    // 1. 上电、初始化传感器
    // BeginSensor(); 你的AS5600初始化已经提前完成

    // 2. 施加固定定向电压，把电机吸到磁对齐位置
    // Uq=3V Ud=0 固定电角度=3π/2
    setTorque_M0(3.0f, 0.0f, 3.0f * PI / 2.0f,sensor0);
    setTorque_M1(3.0f, 0.0f, 3.0f * PI / 2.0f,sensor1);
    // 保持3秒，电机转子缓慢对齐、静止稳定
    HAL_Delay(2000);

    // 3. 读取当前编码器机械角度
    float shaft_mech_angle0 = Sensor_AS5600_getSensorAngle(sensor0);
	  float shaft_mech_angle1 = Sensor_AS5600_getSensorAngle(sensor1);
	
    // 换算当前电角度 = 机械角度 * 极对数
    float current_el_angle0 = shaft_mech_angle0 * pole_pairs;
	  float current_el_angle1 = shaft_mech_angle1 * pole_pairs;
	
    // 角度归一化到0~2PI范围
    current_el_angle0 = _normalizeAngle(current_el_angle0);
	  current_el_angle1 = _normalizeAngle(current_el_angle1);
    
    // 4. 保存为零点偏移量
    sensor0->zero_electric_angle = current_el_angle0;
		sensor1->zero_electric_angle = current_el_angle1;
    
    // 5. 撤除电压，电机松劲
    setTorque_M0(0.0f, 0.0f, 0,sensor0);
    setTorque_M1(0.0f, 0.0f, 0,sensor1);
    // 串口打印校准结果
    //printf("零点电角度校准完成: %.4f rad\r\n", zero_electric_angle);
    
}




//有滤波
float DFOC_M0_Velocity(Sensor_AS5600_t* sensor,LowPassFilter_t* M0_Vel_Flt)
{
  //获取速度数据并滤波
  float vel_M0_ori=Sensor_AS5600_getVelocity(sensor);
  float vel_M0_flit=LowPassFilter_operator(M0_Vel_Flt,DIR*vel_M0_ori);
  return vel_M0_flit;   //考虑方向
}



//===================================================
// 获取电机实际电流
//===================================================
// 返回值：经过滤波处理的q轴电流（A）
float DFOC_M0_Current(Sensor_AS5600_t* sensor,LowPassFilter_t* M0_Current_Flt)
{
  // 1. 获取原始三相电流并计算Iq
  float I_q_M0_ori = cal_Iq_Id(_electricalAngle(sensor));

  // 2. 通过低通滤波器平滑电流信号
  float I_q_M0_flit = LowPassFilter_operator(M0_Current_Flt,I_q_M0_ori);
	
	if(I_q_M0_flit <= 0.01f){
		I_q_M0_flit = 0;
	}
	
  return I_q_M0_flit;
}




/**
  * @brief  角度环 + 速度环 双闭环控制（修复语法错误）
  * @param  Target: 目标角度（rad）
  */

void DFOC_M0_set_Velocity_Angle(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Vel_Flt,
    PIDController_t* angle_loop_M0,
    PIDController_t* vel_loop_M0,
    float Target
) {
	  //Sensor_AS5600_update(&S0);
	
    // 1. 获取当前角度
    float now_angle = (Target - DIR  *  Sensor_AS5600_getAngle(sensor) ) * 180 / PI;
    
    // 2. 角度环计算 → 输出目标速度
    float target_vel = PIDcontroller_operator(angle_loop_M0,now_angle);
    
    // 3. 速度环计算 → 输出 Uq 力矩
    float now_vel = DFOC_M0_Velocity(sensor, M0_Vel_Flt);
	
    float Uq = PIDcontroller_operator(vel_loop_M0, (target_vel - now_vel));
    
    // 4. 获取实时电角度
    float angle_el = _electricalAngle(sensor);
    
    // 5. 输出力矩
    setTorque_M0(Uq, 0.0f, angle_el, sensor);
}


void DFOC_M1_set_Velocity_Angle(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M1_Vel_Flt,
    PIDController_t* angle_loop_M1,
    PIDController_t* vel_loop_M1,
    float Target
) {
	  //Sensor_AS5600_update(&S0);
	
    // 1. 获取当前角度
    float now_angle = (Target - DIR  *  Sensor_AS5600_getAngle(sensor) ) * 180 / PI;
    
    // 2. 角度环计算 → 输出目标速度
    float target_vel = PIDcontroller_operator(angle_loop_M1,now_angle);
    
    // 3. 速度环计算 → 输出 Uq 力矩
    float now_vel = DFOC_M0_Velocity(sensor, M1_Vel_Flt);
	
    float Uq = PIDcontroller_operator(vel_loop_M1, (target_vel - now_vel));
    
    // 4. 获取实时电角度
    float angle_el = _electricalAngle(sensor);
    
    // 5. 输出力矩
    setTorque_M1(Uq, 0.0f, angle_el, sensor);
}




//float now_vel;
	
/**
	速度闭环控制
*/
void DFOC_M0_setVelocity(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Vel_Flt,
    PIDController_t* vel_loop_M0,
    float Target) 
{
    
    // 3. 速度环计算 → 输出 Uq 力矩
    float now_vel = DFOC_M0_Velocity(sensor, M0_Vel_Flt);
	
    float Uq = PIDcontroller_operator(vel_loop_M0, Target - now_vel);
    
    // 4. 获取实时电角度
    float angle_el = _electricalAngle(sensor);
    
    // 5. 输出力矩
    setTorque_M0(Uq, 0.0f, angle_el, sensor);
}


void DFOC_M1_setVelocity(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M1_Vel_Flt,
    PIDController_t* vel_loop_M1,
    float Target) 
{
    
    // 3. 速度环计算 → 输出 Uq 力矩
    float  now_vel = DFOC_M0_Velocity(sensor, M1_Vel_Flt);
	
    float Uq = PIDcontroller_operator(vel_loop_M1, Target - now_vel);
    
    // 4. 获取实时电角度
    float angle_el = _electricalAngle(sensor);
    
    // 5. 输出力矩
    setTorque_M1(Uq, 0.0f, angle_el, sensor);
}



/**
	电流闭环控制
*/

float now_current =0 ;
float Uq = 0;

void DFOC_M0_setUq(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Current_Flt,
    PIDController_t* current_loop_M0,
    float Target) 
{
    now_current = DFOC_M0_Current(sensor, M0_Current_Flt);
	  
	  float now_current_D =Target -  now_current;
	  
    Uq = PIDcontroller_operator(current_loop_M0, Target - now_current);
    
    float angle_el = _electricalAngle(sensor);
    
    setTorque_M0(Uq, 0.0f, angle_el, sensor);
}




float now_angle =0 ;
/**
  * @brief  角度环 + 速度环 + 电流环 串级闭环控制
  * @param  Target: 目标角度
  */
void DFOC_M0_set_Velocity_Angle_Current(
    Sensor_AS5600_t* sensor,
    LowPassFilter_t* M0_Vel_Flt,
    LowPassFilter_t* M0_Current_Flt,
    PIDController_t* angle_loop_M0,
    PIDController_t* vel_loop_M0,
    PIDController_t* current_loop_M0,
    float Target
) {
    
    now_angle = Sensor_AS5600_getAngle(sensor);//获取当前角度
    float target_vel = PIDcontroller_operator(angle_loop_M0, Target - now_angle); // 2. 角度环计算 → 输出目标速度
    
   
    float now_vel = DFOC_M0_Velocity(sensor, M0_Vel_Flt);// 当前速度
    float target_current = PIDcontroller_operator(vel_loop_M0, target_vel - now_vel);//速度环PID -> 输出目标电流，
    
	  float now_current = DFOC_M0_Current(sensor, M0_Current_Flt); //获取当前电流
	  Uq = PIDcontroller_operator(current_loop_M0, target_current - now_current);
	
    float angle_el = _electricalAngle(sensor); // 4. 获取实时电角度
    
    setTorque_M0(Uq, 0.0f, angle_el, sensor); // 5. 输出力矩
}


void DFOC_M0_set_Force_Angle(   //力矩闭环
	  float Target,
		Sensor_AS5600_t* sensor,
		PIDController_t* angle_loop_M0
){
	 
	setTorque_M0(PIDcontroller_operator(angle_loop_M0,(Target -  DIR * Sensor_AS5600_getAngle(sensor) ) *180 / PI ) , 0 , _electricalAngle(sensor),sensor);	
}






/**
	陀螺仪闭环控制
*/
float DFOC_M0_setJY901s(
    PIDController_t* JY901S_loop_M0,
    float Target,		
		float now_vel) 
{
    float Uq = PIDcontroller_operator(JY901S_loop_M0, Target - now_vel)* PI /180;
    
    return Uq;
}




//开环运动代码
//float velocityOpenloop(float target_velocity)
//{
//	uint32_t now_us = micros();
//	
//	float Ts = (now_us - open_loop_timestamp) * 1e-6f;
//	
//	if(Ts <= 0 || Ts > 0.5f) Ts = 1e-3f;
//	
//	// 更新机械角度
//  shaft_angle = _normalizeAngle(shaft_angle + target_velocity * Ts);
//	
//	float Uq = voltage_power_supply/2;
//	
//  // 三相电压输出
//  setPhaseVoltage(Uq, 0, _electricalAngle(shaft_angle, pole_pairs));
//	
//	open_loop_timestamp = now_us;

//  return Uq;
//		
//}


