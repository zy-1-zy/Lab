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
#include "string.h"
#include "as608.h"
#include "rc522.h"
#include <stdio.h>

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
osThreadId defaultTaskHandle;
osThreadId RFIDTaskHandle;
osThreadId ProcessTaskHandle;
osThreadId FingerprintTaskHandle;
osMessageQId attendanceQueueHandle;

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void const * argument);
void StartRFIDTask(void const * argument);
void StartProcessTask(void const * argument);
void StartFingerprintTask(void const * argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* GetIdleTaskMemory prototype (linked to static allocation support) */
void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize );

/* USER CODE BEGIN GET_IDLE_TASK_MEMORY */
static StaticTask_t xIdleTaskTCBBuffer;
static StackType_t xIdleStack[configMINIMAL_STACK_SIZE];

void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize )
{
  *ppxIdleTaskTCBBuffer = &xIdleTaskTCBBuffer;
  *ppxIdleTaskStackBuffer = &xIdleStack[0];
  *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
  /* place for user code */
}
/* USER CODE END GET_IDLE_TASK_MEMORY */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* definition and creation of attendanceQueue */
  osMessageQDef(attendanceQueue, 5, uint32_t);
  attendanceQueueHandle = osMessageCreate(osMessageQ(attendanceQueue), NULL);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of defaultTask */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 128);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  /* definition and creation of RFIDTask */
  osThreadDef(RFIDTask, StartRFIDTask, osPriorityBelowNormal, 0, 128);
  RFIDTaskHandle = osThreadCreate(osThread(RFIDTask), NULL);

  /* definition and creation of ProcessTask */
  osThreadDef(ProcessTask, StartProcessTask, osPriorityAboveNormal, 0, 1028);
  ProcessTaskHandle = osThreadCreate(osThread(ProcessTask), NULL);

  /* definition and creation of FingerprintTask */
  osThreadDef(FingerprintTask, StartFingerprintTask, osPriorityNormal, 0, 512);
  FingerprintTaskHandle = osThreadCreate(osThread(FingerprintTask), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void const * argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  printf("\r\n================================\r\n");
  printf("[System] FreeRTOS Kernel Started!\r\n");
  printf("================================\r\n");
  /* Infinite loop */
  for(;;)
  {
    //翻转电平，让LED闪烁
    HAL_GPIO_TogglePin(HEARTBEAT_LED_GPIO_Port, HEARTBEAT_LED_Pin);

    //打印心跳信息
    printf("[TASK] Default Task Tick ... LED  Toggled.\r\n");
    osDelay(1000);
  }
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_StartRFIDTask */
/**
* @brief Function implementing the RFIDTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartRFIDTask */
void StartRFIDTask(void const * argument)
{
  /* USER CODE BEGIN StartRFIDTask */
  uint8_t status;
  uint8_t card_id[5];
  uint32_t packedMessage;

  //1.初始化RC522
  PCD_Init();
  printf("[RFID] RC522 Module Initialized.\r\n");

  /* Infinite loop */
  for(;;)
  {
    //2.寻卡
    status = PCD_Request(PICC_REQALL,card_id);
    if (status==MI_OK)
    {
      //3.防冲突
      status=PCD_Anticoll(card_id);
      if (status==MI_OK)
      {
        //4、将4字节卡号整合为一个32位整数
        uint32_t id=(card_id[0]<<24)|(card_id[1]<<16)|(card_id[2]<<8)|card_id[3];

        //5.数据整合
        packedMessage=(1UL<<28) | (id & 0x0FFFFFFF);

        printf("[RFID] Card Detected! ID: %08X\r\n", (unsigned int)id);

        //6.发送至处理队列·
        osMessagePut(attendanceQueueHandle, packedMessage,10);

        //成功读卡后延迟一段时间，防止循环过快重复刷卡
        osDelay(1000);
      }

    }
    //7.任务休眠100ms，释放cpu权力
    osDelay(100);
  }
  /* USER CODE END StartRFIDTask */
}

/* USER CODE BEGIN Header_StartProcessTask */
/**
* @brief Function implementing the ProcessTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartProcessTask */
void StartProcessTask(void const * argument)
{
  /* USER CODE BEGIN StartProcessTask */
  osEvent event;//用一个结构体来存从队列里取出来的消息
  char espCmd[64];
  /* Infinite loop */
  for(;;)
  {
    //1.等待队列的消息
    event=osMessageGet(attendanceQueueHandle,osWaitForever);

    //2.检测是否收到了有效的信息
    if (event.status==osEventMessage)
    {
      //取出那压缩的32位数据
      uint32_t receivedData=event.value.v;

      //3.还原数据,对packedmessage进行反向操作
      // 剥离最高 4 位：识别是 1(IC卡) 还是 2(指纹)
      uint8_t method=(receivedData>>28)&0x0F;

      // 剥离低 28 位：这是真实的用户 ID (卡号或指纹ID)
      uint32_t userId=receivedData&0x0FFFFFFF;
     
      if (method==1)
      {
        printf("[Process] 收到打卡数据 | 方式: IC卡 | ID: %lu\r\n", userId);
      }else if (method==2)
      {
        printf("[Process] 收到打卡数据 | 方式: 指纹 | ID: %lu\r\n", userId);
      }

      //4.组装JSON协议，准备发送给esp32
      sprintf(espCmd,"{\"id\":%lu,\"type\":%d}\n", userId, method);

      //5.发送给esp32  ！
      HAL_UART_Transmit(&huart3, (uint8_t*)espCmd, strlen(espCmd), 1000);

      //打印转发日志
      printf("[Process] 已通过 USART3 转发给 ESP32: %s", espCmd);
      printf("----------------------------------------\r\n\n");
    }
    osDelay(1);
  }
  /* USER CODE END StartProcessTask */
}

/* USER CODE BEGIN Header_StartFingerprintTask */
/**
* @brief Function implementing the FingerprintTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartFingerprintTask */
void StartFingerprintTask(void const * argument)
{
  /* USER CODE BEGIN StartFingerprintTask */
  uint16_t finger_id=0;
  uint32_t packedMessage;

  // 【核心修复】：等指纹模块开机 1 秒钟！
  osDelay(1000);

  //确认模块连接
  if (PS_HandShake()!=PS_OK)
  {
    printf("[Finger] Error: AS608 Module not found! Check UART wiring.\r\n");
    osDelay(3000);
  }else
  {
    printf("[Finger] AS608 Module Found!\r\n");
  }

  /* Infinite loop */
  for(;;)
  {
    //1.尝试获取手指图像
    if (PS_GetImage()==PS_OK)
    {
      //2.生成特征到Buffer 1
      if (PS_GenChar(1)==PS_OK)
      {
        //3.在指纹库中搜索匹配
        if (PS_HighSpeedSearch(&finger_id)==PS_OK)
        {
          //4.识别成功，数据打包
          packedMessage=(2UL<<28) | (finger_id & 0x0FFFFFFF);
          printf("[Finger] Match Found! ID: %d\r\n", finger_id);

          //5.发送至消息队列
          osMessagePut(attendanceQueueHandle, packedMessage,10);

          //识别成功后等待两秒，防止手指没移开重复识别
          osDelay(2000);

        }else
        {
          printf("finger no more matches!");
          osDelay(1000);
        }

      }
    }
    osDelay(200);
  }
  /* USER CODE END StartFingerprintTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

