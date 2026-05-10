#ifndef __AS608_H
#define __AS608_H

#include "main.h"
#include "usart.h"

// ==========================================
// AS608 模块状态码
// ==========================================
#define PS_OK                 0x00 // 指令执行完毕/成功
#define PS_COMM_ERR           0x01 // 串口通信超时或收包错误
#define PS_NO_FINGER          0x02 // 传感器上没有手指
#define PS_GET_IMG_ERR        0x03 // 获取图像失败
#define PS_NO_MATCH           0x09 // 指纹库中没搜索到匹配指纹

// ==========================================
// 暴露给 FreeRTOS 任务的核心 API
// ==========================================
uint8_t PS_HandShake(void);                            // 握手测试连接
uint8_t PS_GetImage(void);                             // 探测并录入图像
uint8_t PS_GenChar(uint8_t BufferID);                  // 生成特征
uint8_t PS_HighSpeedSearch(uint16_t *finger_id);       // 搜索指纹库匹配
uint8_t PS_RegModel(void);                             //合成特征并生成模版
uint8_t PS_StoreChar(uint8_t BufferID, uint16_t PageID); // 储存模板到 Flash 库中

#endif