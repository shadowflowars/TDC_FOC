#include "inlineCurrent.h"

extern uint16_t adc_buffer[];

float offset_ia=0;
float offset_ib=0;

float current_a=0;
float current_b=0;
float current_c=0;


 

void calibrateOffsets(void) // 计算偏移量
{
	  float adc_ch0_avg;
    float adc_ch1_avg;
	  for (uint16_t i = 0; i < 200; i += 2)
    {
        adc_ch0_avg+=adc_buffer[i];
        adc_ch1_avg+=adc_buffer[i+1];
    }
	  offset_ia =  adc_ch0_avg / 100;
	  offset_ib =  adc_ch1_avg / 100;	
		
		printf("%.2f == %.2f \r\n ",offset_ia * 3.3f / 4095.0f,offset_ib * 3.3f / 4095.0f);
}




void getPhaseCurrents(void)
{
	
    float adc_ch0_avg = 0;
    float adc_ch1_avg = 0;
	
    for (uint16_t i = 0; i < 200; i += 2)
    {
      adc_ch0_avg += adc_buffer[i] - offset_ia;
      adc_ch1_avg += adc_buffer[i+1] - offset_ib;
			

			
    }
    adc_ch0_avg /= 100; // 通道0平均值
    adc_ch1_avg /= 100; // 通道1平均值
		  
		adc_ch0_avg = 	adc_ch0_avg * 3.3f / 4095.0f;
		adc_ch1_avg = 	adc_ch1_avg * 3.3f / 4095.0f;
		
		adc_ch0_avg =   adc_ch0_avg /(0.005 * 50);
		adc_ch1_avg =   adc_ch1_avg /(0.005 * 50);
		
		current_a = adc_ch0_avg * -1;
		current_b = adc_ch1_avg * -1;
}
