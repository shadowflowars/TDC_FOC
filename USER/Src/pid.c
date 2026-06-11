#include "pid.h"


/**
 * @brief 浮点数限幅函数
 * @param x 输入值
 * @param min 最小值
 * @param max 最大值
 * @return 限幅后的值
 */
static float constrain_f(float x,float min,float max){
	
	if(x>max)return max;
	if(x<min)return min;
	return x;
	
}


void PID_init(PIDController_t* pid, float P, float I, float D, float ramp, float limit) {
    pid->P = P;
    pid->I = I;
    pid->D = D;
    pid->output_ramp = ramp; //输出变化率限制
	
	
    pid->limit = limit;      //输出限幅
    pid->error_prev = 0.0f;  //上一刻误差
    pid->output_prev = 0.0f; //上一刻输出
    pid->integral_prev = 0.0f;//上一刻积分
	
    pid->timestamp_prev = micros(); //上一时刻时间戳
}



// PID计算函数（梯形积分 + 微分 + 积分限幅 + 输出限幅 + 变化率限制）
float PIDcontroller_operator(PIDController_t* pid,float error)
{
	 unsigned long timestamp_now =  micros();  //获取当前时差
	 float Ts = (timestamp_now - pid->timestamp_prev) * 1e-6f ; 
	 if(Ts <=0 || Ts > 0.5f) Ts = 1e-3f;   // 时间异常保护

	 float proportional = pid->P * error;  //P环

	 float integrqal = pid->integral_prev + pid->I*Ts*0.5f*(error + pid->error_prev); //积分
	 integrqal = constrain_f(integrqal,-(pid->limit), pid->limit);//积分限幅

	 float derivative = pid->D *( error - pid->error_prev)/Ts; //D环

	 float output =  proportional +  integrqal + derivative; // 加和

	 output = constrain_f(output,-pid->limit,pid->limit); //输出限幅

	 if(pid->output_ramp > 0)
	 {
		 float output_rate = (output - pid->output_prev)/Ts;
		 if(output_rate > pid->output_ramp)
			  output = pid->output_prev + pid->output_ramp*Ts;
		 else if (output_rate < - pid->output_ramp)
			  output = pid->output_prev - pid->output_ramp*Ts;
	 }

	  pid->integral_prev = integrqal;
    pid->output_prev = output;
    pid->error_prev = error;
    pid->timestamp_prev = timestamp_now;

	  return output;
}


