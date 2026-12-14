//
// Created by hlh on 2026/12/8.
//

#include "G90.h"

#include "cmsis_os2.h"
#include "main.h"
#include "tim.h"

void G90_Init()
{
    //初始化舵机为0度（关）
    __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, 50);
}

void G90_Start()
{
    //启动舵机（由90度到0度，即由开到关）
    __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, 150);
    HAL_Delay(3000);
    __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, 50);
    HAL_Delay(1000);
}

