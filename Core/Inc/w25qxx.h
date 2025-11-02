// w25qxx.h - W25Qxx SPI Flash Driver
// Supports W25Q16, W25Q32, W25Q64, W25Q128

#ifndef W25QXX_H
#define W25QXX_H

#include <stdint.h>
#include <stdbool.h>
#include "main.h"

// ============================================================================
// W25Qxx Commands
// ============================================================================
#define W25QXX_CMD_WRITE_ENABLE         0x06
#define W25QXX_CMD_WRITE_DISABLE        0x04
#define W25QXX_CMD_READ_STATUS_REG1     0x05
#define W25QXX_CMD_READ_STATUS_REG2     0x35
#define W25QXX_CMD_WRITE_STATUS_REG     0x01
#define W25QXX_CMD_PAGE_PROGRAM         0x02
#define W25QXX_CMD_QUAD_PAGE_PROGRAM    0x32
#define W25QXX_CMD_BLOCK_ERASE_64K      0xD8
#define W25QXX_CMD_BLOCK_ERASE_32K      0x52
#define W25QXX_CMD_SECTOR_ERASE_4K      0x20
#define W25QXX_CMD_CHIP_ERASE           0xC7
#define W25QXX_CMD_ERASE_SUSPEND        0x75
#define W25QXX_CMD_ERASE_RESUME         0x7A
#define W25QXX_CMD_POWER_DOWN           0xB9
#define W25QXX_CMD_HIGH_PERF_MODE       0xA3
#define W25QXX_CMD_CONTINUOUS_READ_RST  0xFF
#define W25QXX_CMD_RELEASE_POWER_DOWN   0xAB
#define W25QXX_CMD_DEVICE_ID            0xAB
#define W25QXX_CMD_MANUFACTURER_ID      0x90
#define W25QXX_CMD_JEDEC_ID             0x9F
#define W25QXX_CMD_READ_DATA            0x03
#define W25QXX_CMD_FAST_READ            0x0B
#define W25QXX_CMD_READ_UNIQUE_ID       0x4B

// Status Register bits
#define W25QXX_STATUS_BUSY              0x01
#define W25QXX_STATUS_WEL               0x02

// ============================================================================
// W25Qxx Configuration
// ============================================================================
#define W25QXX_PAGE_SIZE                256
#define W25QXX_SECTOR_SIZE              4096
#define W25QXX_BLOCK_SIZE_32K           32768
#define W25QXX_BLOCK_SIZE_64K           65536

// Timeouts (milliseconds)
#define W25QXX_TIMEOUT_PAGE_PROGRAM     3
#define W25QXX_TIMEOUT_SECTOR_ERASE     400
#define W25QXX_TIMEOUT_BLOCK_ERASE      2000
#define W25QXX_TIMEOUT_CHIP_ERASE       200000

// ============================================================================
// W25Qxx Device Info
// ============================================================================
typedef enum {
    W25Q16  = 0x15,  // 2MB
    W25Q32  = 0x16,  // 4MB
    W25Q64  = 0x17,  // 8MB
    W25Q128 = 0x18   // 16MB
} w25qxx_type_t;

typedef struct {
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    w25qxx_type_t type;
    uint32_t capacity_bytes;
    uint16_t page_count;
    uint32_t sector_count;
    uint32_t block_count;
    bool initialized;
} w25qxx_t;

// ============================================================================
// Function Declarations
// ============================================================================

// Initialization
bool w25qxx_init(w25qxx_t *dev, SPI_HandleTypeDef *hspi,
                 GPIO_TypeDef *cs_port, uint16_t cs_pin);
void w25qxx_reset(w25qxx_t *dev);

// Identification
uint16_t w25qxx_read_manufacturer_id(w25qxx_t *dev);
uint32_t w25qxx_read_jedec_id(w25qxx_t *dev);
void w25qxx_read_unique_id(w25qxx_t *dev, uint8_t *id);

// Status
uint8_t w25qxx_read_status_register(w25qxx_t *dev, uint8_t reg_num);
bool w25qxx_is_busy(w25qxx_t *dev);
void w25qxx_wait_busy(w25qxx_t *dev);

// Read Operations
void w25qxx_read(w25qxx_t *dev, uint32_t addr, uint8_t *buffer, uint32_t len);
void w25qxx_fast_read(w25qxx_t *dev, uint32_t addr, uint8_t *buffer, uint32_t len);

// Write Operations
void w25qxx_write_enable(w25qxx_t *dev);
void w25qxx_write_disable(w25qxx_t *dev);
void w25qxx_write_page(w25qxx_t *dev, uint32_t page_addr, uint8_t *buffer, uint32_t len);
void w25qxx_write(w25qxx_t *dev, uint32_t addr, uint8_t *buffer, uint32_t len);

// Erase Operations
void w25qxx_erase_sector(w25qxx_t *dev, uint32_t sector_addr);
void w25qxx_erase_block_32k(w25qxx_t *dev, uint32_t block_addr);
void w25qxx_erase_block_64k(w25qxx_t *dev, uint32_t block_addr);
void w25qxx_erase_chip(w25qxx_t *dev);

// Power Management
void w25qxx_power_down(w25qxx_t *dev);
void w25qxx_wake_up(w25qxx_t *dev);

// Utility Functions
uint32_t w25qxx_page_to_sector(uint32_t page);
uint32_t w25qxx_page_to_block(uint32_t page);
uint32_t w25qxx_sector_to_block(uint32_t sector);
uint32_t w25qxx_sector_to_page(uint32_t sector);

#endif // W25QXX_H
