#ifndef __RC522_H
#define __RC522_H

#include "main.h"
#include "spi.h"

// ==========================================
// 硬件引脚绑定
// ==========================================
#define RC522_CS_Enable()   HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_RESET)
#define RC522_CS_Disable()  HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_SET)
#define RC522_RST_Enable()  HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_RESET)
#define RC522_RST_Disable() HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_SET)

// ==========================================
// RC522 命令字
// ==========================================
#define PCD_IDLE              0x00               // 取消当前命令
#define PCD_AUTHENT           0x0E               // 验证密钥
#define PCD_RECEIVE           0x08               // 接收数据
#define PCD_TRANSMIT          0x04               // 发送数据
#define PCD_TRANSCEIVE        0x0C               // 发送并接收数据
#define PCD_RESETPHASE        0x0F               // 复位
#define PCD_CALCCRC           0x03               // CRC计算

// ==========================================
// PICC 卡片命令字
// ==========================================
#define PICC_REQIDL           0x26               // 寻天线区内未进入休眠状态的卡
#define PICC_REQALL           0x52               // 寻天线区内全部卡
#define PICC_ANTICOLL         0x93               // 防冲撞
#define PICC_SElECTTAG        0x93               // 选卡
#define PICC_HALT             0x50               // 休眠

// ==========================================
// RC522 核心寄存器地址 (左移1位后)
// ==========================================
#define CommandReg            0x01
#define ComIEnReg             0x02
#define DivlEnReg             0x03
#define ComIrqReg             0x04
#define DivIrqReg             0x05
#define ErrorReg              0x06
#define Status1Reg            0x07
#define Status2Reg            0x08
#define FIFODataReg           0x09
#define FIFOLevelReg          0x0A
#define WaterLevelReg         0x0B
#define ControlReg            0x0C
#define BitFramingReg         0x0D
#define CollReg               0x0E
#define ModeReg               0x11
#define TxModeReg             0x12
#define RxModeReg             0x13
#define TxControlReg          0x14
#define TxAutoReg             0x15
#define TModeReg              0x2A
#define TPrescalerReg         0x2B
#define TReloadRegH           0x2C
#define TReloadRegL           0x2D

// ==========================================
// 状态码与常量
// ==========================================
#define MI_OK                 0
#define MI_NOTAGERR           1
#define MI_ERR                2
#define MAX_LEN               16 // 缓冲区最大长度

// API 声明
void PCD_Init(void);
uint8_t PCD_Request(uint8_t reqMode, uint8_t *TagType);
uint8_t PCD_Anticoll(uint8_t *snr);

#endif