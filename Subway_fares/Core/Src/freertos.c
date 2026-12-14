/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for CamTask */
osThreadId_t CamTaskHandle;
const osThreadAttr_t CamTask_attributes = {
  .name = "CamTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for AppTask */
osThreadId_t AppTaskHandle;
const osThreadAttr_t AppTask_attributes = {
  .name = "AppTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for G90Task */
osThreadId_t G90TaskHandle;
const osThreadAttr_t G90Task_attributes = {
  .name = "G90Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for KeyTask */
osThreadId_t KeyTaskHandle;
const osThreadAttr_t KeyTask_attributes = {
  .name = "KeyTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for WifiTask */
osThreadId_t WifiTaskHandle;
const osThreadAttr_t WifiTask_attributes = {
  .name = "WifiTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for UART1_TX_Mutex */
osMutexId_t UART1_TX_MutexHandle;
const osMutexAttr_t UART1_TX_Mutex_attributes = {
  .name = "UART1_TX_Mutex"
};
/* Definitions for QR_Ready */
osSemaphoreId_t QR_ReadyHandle;
const osSemaphoreAttr_t QR_Ready_attributes = {
  .name = "QR_Ready"
};
/* Definitions for Key_Pressed */
osSemaphoreId_t Key_PressedHandle;
const osSemaphoreAttr_t Key_Pressed_attributes = {
  .name = "Key_Pressed"
};
/* Definitions for Gate_Open */
osSemaphoreId_t Gate_OpenHandle;
const osSemaphoreAttr_t Gate_Open_attributes = {
  .name = "Gate_Open"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartCamTask(void *argument);
void StartAppTask(void *argument);
void StartG90Task(void *argument);
void StartKeyTask(void *argument);
void StartWifiTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of UART1_TX_Mutex */
  UART1_TX_MutexHandle = osMutexNew(&UART1_TX_Mutex_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of QR_Ready */
  QR_ReadyHandle = osSemaphoreNew(1, 0, &QR_Ready_attributes);

  /* creation of Key_Pressed */
  Key_PressedHandle = osSemaphoreNew(1, 0, &Key_Pressed_attributes);

  /* creation of Gate_Open */
  Gate_OpenHandle = osSemaphoreNew(1, 0, &Gate_Open_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of CamTask */
  CamTaskHandle = osThreadNew(StartCamTask, NULL, &CamTask_attributes);

  /* creation of AppTask */
  AppTaskHandle = osThreadNew(StartAppTask, NULL, &AppTask_attributes);

  /* creation of G90Task */
  G90TaskHandle = osThreadNew(StartG90Task, NULL, &G90Task_attributes);

  /* creation of KeyTask */
  KeyTaskHandle = osThreadNew(StartKeyTask, NULL, &KeyTask_attributes);

  /* creation of WifiTask */
  WifiTaskHandle = osThreadNew(StartWifiTask, NULL, &WifiTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartCamTask */
/**
  * @brief  Function implementing the CamTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartCamTask */
__weak void StartCamTask(void *argument)
{
  /* USER CODE BEGIN StartCamTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartCamTask */
}

/* USER CODE BEGIN Header_StartAppTask */
/**
* @brief Function implementing the AppTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartAppTask */
__weak void StartAppTask(void *argument)
{
  /* USER CODE BEGIN StartAppTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartAppTask */
}

/* USER CODE BEGIN Header_StartG90Task */
/**
* @brief Function implementing the G90Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartG90Task */
__weak void StartG90Task(void *argument)
{
  /* USER CODE BEGIN StartG90Task */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartG90Task */
}

/* USER CODE BEGIN Header_StartKeyTask */
/**
* @brief Function implementing the KeyTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartKeyTask */
__weak void StartKeyTask(void *argument)
{
  /* USER CODE BEGIN StartKeyTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartKeyTask */
}

/* USER CODE BEGIN Header_StartWifiTask */
/**
* @brief Function implementing the WifiTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartWifiTask */
__weak void StartWifiTask(void *argument)
{
  /* USER CODE BEGIN StartWifiTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartWifiTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

