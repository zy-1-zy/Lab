#include "as608.h"

// 引入我们在 CubeMX 里配置的接指纹的串口（USART2）
extern UART_HandleTypeDef huart2;

// ==========================================
// 底层函数：发送指令包
// ==========================================
static void PS_SendCommand(uint8_t *cmd, uint16_t len) {

    __HAL_UART_FLUSH_DRREGISTER(&huart2);
    // 包含 包头(2) + 芯片地址(4) + 包标识(1:命令包)
    uint8_t head[9] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x01};
    uint16_t sum = 0x01; // 校验和初始值(包含包标识)
    uint8_t length_high = (len + 2) >> 8;
    uint8_t length_low = (len + 2) & 0xFF;

    // 1. 发送包头等前置数据
    HAL_UART_Transmit(&huart2, head, 7, 100);
    HAL_UART_Transmit(&huart2, &length_high, 1, 100);
    HAL_UART_Transmit(&huart2, &length_low, 1, 100);

    sum += length_high + length_low;

    // 2. 发送具体指令并累加校验和
    for (uint16_t i = 0; i < len; i++) {
        HAL_UART_Transmit(&huart2, &cmd[i], 1, 100);
        sum += cmd[i];
    }

    // 3. 发送校验和
    uint8_t sum_high = sum >> 8;
    uint8_t sum_low = sum & 0xFF;
    HAL_UART_Transmit(&huart2, &sum_high, 1, 100);
    HAL_UART_Transmit(&huart2, &sum_low, 1, 100);
}

// ==========================================
// 底层函数：接收应答包并提取确认码
// ==========================================
static uint8_t PS_ReceiveAck(uint8_t *receive_buf, uint16_t timeout_ms) {
    uint8_t rx_byte;
    uint16_t index = 0;
    uint32_t start_time = HAL_GetTick(); // 使用系统滴答定时器记录超时

    // 【核心护甲】：清除 FreeRTOS 多任务带来的 UART 溢出死锁！
    __HAL_UART_CLEAR_OREFLAG(&huart2);

    // 阻塞接收应答包（在 RTOS 任务中调用，它只会阻塞当前任务，不会卡死系统）
    while (timeout_ms--) {
        if (HAL_UART_Receive(&huart2, &rx_byte, 1, 1) == HAL_OK) {
            //严格死守包头 EF 01
            if (index == 0 && rx_byte != 0xEF) continue; // 第一字节不是EF，丢弃
            if (index == 1 && rx_byte != 0x01) { index = 0; continue; } // 第二字节不是01，重头再来

            receive_buf[index++] = rx_byte;
            // 收到完整的 12 字节基础应答包
            if (index >= 12) {
                return receive_buf[9]; // 第 9 个字节是模块返回的确认码(PS_OK等)
            }
        }
    }
    return PS_COMM_ERR; // 超时，通信失败
}

// ==========================================
// 业务 API 0: 握手测试连接 (心跳包)
// ==========================================
uint8_t PS_HandShake(void) {
    uint8_t cmd = 0x1D; // 指令码 0x1D: 读有效模板个数
    uint8_t rx_buf[16];



    PS_SendCommand(&cmd, 1);
    // 如果能成功收到应答包，说明线接对了且模块正常
    if (PS_ReceiveAck(rx_buf, 200) == PS_OK) {
        return PS_OK;
    }
    return PS_COMM_ERR;
}

// ==========================================
// 业务 API 1: 探测并录入图像
// ==========================================
uint8_t PS_GetImage(void) {
    uint8_t cmd = 0x01; // 指令码 0x01: GetImage
    uint8_t rx_buf[16];

    __HAL_UART_FLUSH_DRREGISTER(&huart2);

    PS_SendCommand(&cmd, 1);
    return PS_ReceiveAck(rx_buf, 200);
}

// ==========================================
// 业务 API 2: 生成特征并存入 Buffer
// ==========================================
uint8_t PS_GenChar(uint8_t BufferID) {
    uint8_t cmd[2] = {0x02, BufferID}; // 指令码 0x02: GenChar + 目标 Buffer
    uint8_t rx_buf[16];

    PS_SendCommand(cmd, 2);
    return PS_ReceiveAck(rx_buf, 300); // 生成特征需要一点时间，超时设为300ms
}

// ==========================================
// 业务 API 3: 在指纹库中高速搜索匹配
// ==========================================
uint8_t PS_HighSpeedSearch(uint16_t *finger_id) {
    // 指令0x04 + Buffer1 + 起始页0x0000 + 搜索数量0x012C(300个)
    uint8_t cmd[6] = {0x04, 0x01, 0x00, 0x00, 0x01, 0x2C};
    uint8_t rx_buf[16];
    uint8_t status;

    PS_SendCommand(cmd, 6);
    status = PS_ReceiveAck(rx_buf, 500); // 搜索比较耗时，超时设为500ms

    if (status == PS_OK) {
        // 若搜索成功，识别到的指纹 ID 存放在应答包的第 10 和 11 字节
        *finger_id = (rx_buf[10] << 8) + rx_buf[11];
    }
    return status;
}
// ==========================================
// 业务 API 4: 合并两个 Buffer 中的特征生成指纹模板
// ==========================================
uint8_t PS_RegModel(void) {
    uint8_t cmd = 0x05; // 指令码 0x05: RegModel
    uint8_t rx_buf[16];

    PS_SendCommand(&cmd, 1);
    return PS_ReceiveAck(rx_buf, 300); // 合并特征大约需要 100-300ms
}

// ==========================================
// 业务 API 5: 将模板储存到指纹模块内部的 Flash 数据库
// ==========================================
uint8_t PS_StoreChar(uint8_t BufferID, uint16_t PageID) {
    uint8_t cmd[4] = {
        0x06,               // 指令码 0x06: StoreChar
        BufferID,           // 存放特征的缓冲区 (通常是 1 或 2)
        (uint8_t)(PageID >> 8),   // 位置高8位 (指纹库位置 ID)
        (uint8_t)(PageID & 0xFF)  // 位置低8位
    };
    uint8_t rx_buf[16];

    PS_SendCommand(cmd, 4);
    return PS_ReceiveAck(rx_buf, 500); // 写入 Flash 较慢，超时设长一点
}