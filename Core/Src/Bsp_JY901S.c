#include "Bsp_JY901S.h"
#include "dma.h"
#include "usart.h"
#include <string.h>

JY901S_Data_t jy901s;
uint8_t jy901s_rx_buf[JY901S_RX_BUF_SIZE];

void JY901S_Init(void)
{
    memset(&jy901s, 0, sizeof(jy901s));
    HAL_UARTEx_ReceiveToIdle_DMA(&huart2, jy901s_rx_buf, JY901S_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
}

void JY901S_Parse(uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i + 10 < len; i++) {
        if (data[i] != 0x55) continue;
        if (data[i + 1] != 0x53) continue;

        uint8_t sum = 0;
        for (uint8_t j = 0; j < 10; j++) {
            sum += data[i + j];
        }
        if (sum != data[i + 10]) continue;

        int16_t roll_raw  = (int16_t)((uint16_t)data[i + 3] << 8 | data[i + 2]);
        int16_t pitch_raw = (int16_t)((uint16_t)data[i + 5] << 8 | data[i + 4]);
        int16_t yaw_raw   = (int16_t)((uint16_t)data[i + 7] << 8 | data[i + 6]);

        jy901s.roll  = roll_raw  / 32768.0f * 180.0f;
        jy901s.pitch = pitch_raw / 32768.0f * 180.0f;
        jy901s.yaw   = yaw_raw   / 32768.0f * 180.0f;
        jy901s.data_ready = 1;

        i += 10;
    }
}
