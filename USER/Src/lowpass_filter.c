#include "lowpass_filter.h"




void LPF_init(LowPassFilter_t* lpf, float Tf) {
    lpf->Tf = Tf;              /* 时间常数：越大滤波效果越强，响应越慢 */
    lpf->y_prev = 0.0f;       /* 上一次滤波输出值 */
    lpf->timestamp_prev = micros();  /* 上次执行时间戳 */
}


float LowPassFilter_operator(LowPassFilter_t* lpf,float x)
{
	 uint32_t timestamp =  micros();
	 float dt = (timestamp -lpf->timestamp_prev)*1e-6f;
	
	 if(dt < 0.0f) dt = 1e-3f;
	 else if(dt > 0.3f) {
			lpf->y_prev = x;
		  lpf->timestamp_prev = timestamp;
		  return x;
	 }
	 
	 float alpha = lpf->Tf/(lpf->Tf + dt);
	 float y = alpha*lpf->y_prev  + (1.0f - alpha)*x;
	 lpf->y_prev = y;
	 lpf->timestamp_prev = timestamp;
	 return y;
}

