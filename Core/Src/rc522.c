#include "rc522.h"

extern SPI_HandleTypeDef hspi1;

// ==========================================
// 底层 SPI 通信与寄存器操作
// ==========================================
static uint8_t SPI_RC522_SendByte(uint8_t byte) {
    uint8_t rx_data = 0;
    HAL_SPI_TransmitReceive(&hspi1, &byte, &rx_data, 1, 100);
    return rx_data;
}

static void Write_RC522(uint8_t addr, uint8_t val) {
    RC522_CS_Enable();
    SPI_RC522_SendByte((addr << 1) & 0x7E); 
    SPI_RC522_SendByte(val);
    RC522_CS_Disable();
}

static uint8_t Read_RC522(uint8_t addr) {
    uint8_t val;
    RC522_CS_Enable();
    SPI_RC522_SendByte(((addr << 1) & 0x7E) | 0x80); 
    val = SPI_RC522_SendByte(0x00);
    RC522_CS_Disable();
    return val;
}

static void SetBitMask(uint8_t reg, uint8_t mask) {
    uint8_t tmp = Read_RC522(reg);
    Write_RC522(reg, tmp | mask);  
}

static void ClearBitMask(uint8_t reg, uint8_t mask) {
    uint8_t tmp = Read_RC522(reg);
    Write_RC522(reg, tmp & (~mask));  
}

// ==========================================
// 核心状态机：通过 FIFO 与卡片交互数据
// ==========================================
static uint8_t PCD_ComMF522(uint8_t Command, uint8_t *pInData, uint8_t InLenByte, uint8_t *pOutData, uint32_t *pOutLenBit) {
    uint8_t status = MI_ERR;
    uint8_t irqEn = 0x00;
    uint8_t waitIRq = 0x00;
    uint8_t lastBits;
    uint8_t n;
    uint32_t i;

    switch (Command) {
        case PCD_AUTHENT:     // 认证密钥
            irqEn = 0x12;
            waitIRq = 0x10;
            break;
        case PCD_TRANSCEIVE:  // 发送并接收数据
            irqEn = 0x77;
            waitIRq = 0x30;
            break;
        default:
            break;
    }

    Write_RC522(ComIEnReg, irqEn | 0x80); // 允许中断请求
    ClearBitMask(ComIrqReg, 0x80);        // 清除所有中断请求标志
    SetBitMask(FIFOLevelReg, 0x80);       // FlushBuffer=1, 清空FIFO
    Write_RC522(CommandReg, PCD_IDLE);    // 停止当前命令

    // 将数据写入 FIFO
    for (i = 0; i < InLenByte; i++) {
        Write_RC522(FIFODataReg, pInData[i]);
    }

    // 执行命令
    Write_RC522(CommandReg, Command);
    if (Command == PCD_TRANSCEIVE) {
        SetBitMask(BitFramingReg, 0x80);  // StartSend=1, 触发数据发送
    }

    // 等待接收完成 (超时控制)
    i = 2000; // 这里的循环次数相当于超时阈值，防止卡死
    do {
        n = Read_RC522(ComIrqReg);
        i--;
    } while ((i != 0) && !(n & 0x01) && !(n & waitIRq));

    ClearBitMask(BitFramingReg, 0x80);    // StartSend=0

    if (i != 0) {
        if (!(Read_RC522(ErrorReg) & 0x1B)) { // 检查 BufferOvfl, CollErr, CRCErr, ProtocolErr
            status = MI_OK;
            if (n & irqEn & 0x01) {
                status = MI_NOTAGERR; // 没找到卡
            }
            if (Command == PCD_TRANSCEIVE) {
                n = Read_RC522(FIFOLevelReg); // 读取 FIFO 中接收到的字节数
                uint8_t l = n;
                lastBits = Read_RC522(ControlReg) & 0x07;
                if (lastBits) {
                    *pOutLenBit = (n - 1) * 8 + lastBits;
                } else {
                    *pOutLenBit = n * 8;
                }
                if (n == 0) n = 1;
                if (n > MAX_LEN) n = MAX_LEN;
                
                // 将 FIFO 数据读出到外部缓冲区
                for (i = 0; i < n; i++) {
                    pOutData[i] = Read_RC522(FIFODataReg);
                }
            }
        } else {
            status = MI_ERR;
        }
    }
    return status;
}

// ==========================================
// 暴露给用户的 API
// ==========================================

void PCD_Init(void) {
    RC522_RST_Disable();
    HAL_Delay(50);
    
    Write_RC522(CommandReg, PCD_RESETPHASE); // 软复位
    HAL_Delay(50);
    
    // 配置射频定时器，确保底层时序稳定
    Write_RC522(TModeReg, 0x8D);      // Tauto=1, 定时器设置
    Write_RC522(TPrescalerReg, 0x3E); // TModeReg[3..0] + TPrescalerReg
    Write_RC522(TReloadRegL, 30);           
    Write_RC522(TReloadRegH, 0);
    Write_RC522(TxAutoReg, 0x40);     // 100%ASK
    Write_RC522(ModeReg, 0x3D);       // CRC初始值 0x6363

    // 打开天线
    uint8_t temp = Read_RC522(TxControlReg);
    if (!(temp & 0x03)) {
        SetBitMask(TxControlReg, 0x03);
    }
}

uint8_t PCD_Request(uint8_t reqMode, uint8_t *TagType) {
    uint8_t status;
    uint32_t backBits;

    Write_RC522(BitFramingReg, 0x07); // TxLastBists = BitFramingReg[2..0]
    TagType[0] = reqMode;
    
    // 真正的寻卡交互：将 0x52 (请求所有卡) 发给卡片，期望收到 2 字节的卡片类型 (ATQA)
    status = PCD_ComMF522(PCD_TRANSCEIVE, TagType, 1, TagType, &backBits);
    
    if ((status != MI_OK) || (backBits != 0x10)) {
        status = MI_ERR;
    }
    return status;
}

uint8_t PCD_Anticoll(uint8_t *snr) {
    uint8_t status;
    uint8_t i;
    uint8_t snr_check = 0;
    uint32_t unLen;

    Write_RC522(BitFramingReg, 0x00); // 接收所有位
    
    snr[0] = PICC_ANTICOLL;
    snr[1] = 0x20;
    
    // 真正的防冲突交互：要求卡片返回它的 UID (4字节) 和 校验字节 (1字节)
    status = PCD_ComMF522(PCD_TRANSCEIVE, snr, 2, snr, &unLen);
    
    if (status == MI_OK) {
        // 进行严谨的 BCC 校验（异或校验）
        for (i = 0; i < 4; i++) {
            snr_check ^= snr[i];
        }
        if (snr_check != snr[4]) {
            status = MI_ERR; // 校验失败，说明通信受到干扰或有多张卡冲突
        }
    }
    return status;
}