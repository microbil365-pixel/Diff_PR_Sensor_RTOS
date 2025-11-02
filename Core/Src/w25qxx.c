// w25qxx.c - W25Qxx SPI Flash Driver Implementation

#include "w25qxx.h"
#include <string.h>

// ============================================================================
// Private Functions
// ============================================================================

static inline void w25qxx_cs_low(w25qxx_t *dev)
{
    HAL_GPIO_WritePin(dev->cs_port, dev->cs_pin, GPIO_PIN_RESET);
}

static inline void w25qxx_cs_high(w25qxx_t *dev)
{
    HAL_GPIO_WritePin(dev->cs_port, dev->cs_pin, GPIO_PIN_SET);
}

static void w25qxx_spi_transmit(w25qxx_t *dev, uint8_t *data, uint16_t len)
{
    HAL_SPI_Transmit(dev->hspi, data, len, HAL_MAX_DELAY);
}

static void w25qxx_spi_receive(w25qxx_t *dev, uint8_t *data, uint16_t len)
{
    HAL_SPI_Receive(dev->hspi, data, len, HAL_MAX_DELAY);
}

static void w25qxx_send_cmd(w25qxx_t *dev, uint8_t cmd) {
    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, &cmd, 1);
    w25qxx_cs_high(dev);
}

static void w25qxx_send_cmd_addr(w25qxx_t *dev, uint8_t cmd, uint32_t addr)
{
    uint8_t buffer[4];
    buffer[0] = cmd;
    buffer[1] = (addr >> 16) & 0xFF;
    buffer[2] = (addr >> 8) & 0xFF;
    buffer[3] = addr & 0xFF;

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, buffer, 4);
    w25qxx_cs_high(dev);
}

// ============================================================================
// Initialization
// ============================================================================

bool w25qxx_init(w25qxx_t *dev, SPI_HandleTypeDef *hspi,
                 GPIO_TypeDef *cs_port, uint16_t cs_pin) {
    dev->hspi = hspi;
    dev->cs_port = cs_port;
    dev->cs_pin = cs_pin;
    dev->initialized = false;

    // CS High (deselect)
    w25qxx_cs_high(dev);
    HAL_Delay(10);

    // Read JEDEC ID
    uint32_t jedec_id = w25qxx_read_jedec_id(dev);
    uint8_t capacity = (jedec_id >> 0) & 0xFF;

    // Determine device type
    switch (capacity)
    {
        case 0x15: dev->type = W25Q16;  dev->capacity_bytes = 2  * 1024 * 1024; break;
        case 0x16: dev->type = W25Q32;  dev->capacity_bytes = 4  * 1024 * 1024; break;
        case 0x17: dev->type = W25Q64;  dev->capacity_bytes = 8  * 1024 * 1024; break;
        case 0x18: dev->type = W25Q128; dev->capacity_bytes = 16 * 1024 * 1024; break;
        default: return false;
    }

    dev->page_count = dev->capacity_bytes / W25QXX_PAGE_SIZE;
    dev->sector_count = dev->capacity_bytes / W25QXX_SECTOR_SIZE;
    dev->block_count = dev->capacity_bytes / W25QXX_BLOCK_SIZE_64K;
    dev->initialized = true;

    return true;
}

void w25qxx_reset(w25qxx_t *dev)
{
    uint8_t cmd = 0x66; // Enable Reset
    w25qxx_send_cmd(dev, cmd);
    HAL_Delay(1);

    cmd = 0x99; // Reset Device
    w25qxx_send_cmd(dev, cmd);
    HAL_Delay(1);
}

// ============================================================================
// Identification
// ============================================================================

uint16_t w25qxx_read_manufacturer_id(w25qxx_t *dev)
{
    uint8_t cmd[4] = {W25QXX_CMD_MANUFACTURER_ID, 0x00, 0x00, 0x00};
    uint8_t data[2];

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, cmd, 4);
    w25qxx_spi_receive(dev, data, 2);
    w25qxx_cs_high(dev);

    return (data[0] << 8) | data[1];
}

uint32_t w25qxx_read_jedec_id(w25qxx_t *dev)
{
    uint8_t cmd = W25QXX_CMD_JEDEC_ID;
    uint8_t data[3];

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, &cmd, 1);
    w25qxx_spi_receive(dev, data, 3);
    w25qxx_cs_high(dev);

    return (data[0] << 16) | (data[1] << 8) | data[2];
}

void w25qxx_read_unique_id(w25qxx_t *dev, uint8_t *id)
{
    uint8_t cmd[5] = {W25QXX_CMD_READ_UNIQUE_ID, 0x00, 0x00, 0x00, 0x00};

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, cmd, 5);
    w25qxx_spi_receive(dev, id, 8);
    w25qxx_cs_high(dev);
}

// ============================================================================
// Status
// ============================================================================

uint8_t w25qxx_read_status_register(w25qxx_t *dev, uint8_t reg_num)
{
    uint8_t cmd = (reg_num == 1) ? W25QXX_CMD_READ_STATUS_REG1 : W25QXX_CMD_READ_STATUS_REG2;
    uint8_t status;

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, &cmd, 1);
    w25qxx_spi_receive(dev, &status, 1);
    w25qxx_cs_high(dev);

    return status;
}

bool w25qxx_is_busy(w25qxx_t *dev)
{
    uint8_t status = w25qxx_read_status_register(dev, 1);
    return (status & W25QXX_STATUS_BUSY) != 0;
}

void w25qxx_wait_busy(w25qxx_t *dev)
{
    while (w25qxx_is_busy(dev)) {
        HAL_Delay(1);
    }
}

// ============================================================================
// Read Operations
// ============================================================================

void w25qxx_read(w25qxx_t *dev, uint32_t addr, uint8_t *buffer, uint32_t len)
{
    uint8_t cmd[4];
    cmd[0] = W25QXX_CMD_READ_DATA;
    cmd[1] = (addr >> 16) & 0xFF;
    cmd[2] = (addr >> 8) & 0xFF;
    cmd[3] = addr & 0xFF;

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, cmd, 4);
    w25qxx_spi_receive(dev, buffer, len);
    w25qxx_cs_high(dev);
}

void w25qxx_fast_read(w25qxx_t *dev, uint32_t addr, uint8_t *buffer, uint32_t len)
{
    uint8_t cmd[5];
    cmd[0] = W25QXX_CMD_FAST_READ;
    cmd[1] = (addr >> 16) & 0xFF;
    cmd[2] = (addr >> 8) & 0xFF;
    cmd[3] = addr & 0xFF;
    cmd[4] = 0x00; // Dummy byte

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, cmd, 5);
    w25qxx_spi_receive(dev, buffer, len);
    w25qxx_cs_high(dev);
}

// ============================================================================
// Write Operations
// ============================================================================

void w25qxx_write_enable(w25qxx_t *dev)
{
    w25qxx_send_cmd(dev, W25QXX_CMD_WRITE_ENABLE);
}

void w25qxx_write_disable(w25qxx_t *dev)
{
    w25qxx_send_cmd(dev, W25QXX_CMD_WRITE_DISABLE);
}

void w25qxx_write_page(w25qxx_t *dev, uint32_t page_addr, uint8_t *buffer, uint32_t len)
{
    if (len > W25QXX_PAGE_SIZE) len = W25QXX_PAGE_SIZE;

    uint32_t addr = page_addr * W25QXX_PAGE_SIZE;
    uint8_t cmd[4];
    cmd[0] = W25QXX_CMD_PAGE_PROGRAM;
    cmd[1] = (addr >> 16) & 0xFF;
    cmd[2] = (addr >> 8) & 0xFF;
    cmd[3] = addr & 0xFF;

    w25qxx_write_enable(dev);

    w25qxx_cs_low(dev);
    w25qxx_spi_transmit(dev, cmd, 4);
    w25qxx_spi_transmit(dev, buffer, len);
    w25qxx_cs_high(dev);

    w25qxx_wait_busy(dev);
}

void w25qxx_write(w25qxx_t *dev, uint32_t addr, uint8_t *buffer, uint32_t len)
{
    uint32_t page_addr = addr / W25QXX_PAGE_SIZE;
    uint32_t page_offset = addr % W25QXX_PAGE_SIZE;
    uint32_t remaining = len;
    uint32_t offset = 0;

    // First page (may be partial)
    if (page_offset != 0)
    {
        uint32_t write_len = W25QXX_PAGE_SIZE - page_offset;
        if (write_len > remaining) write_len = remaining;

        w25qxx_write_page(dev, page_addr, buffer, write_len);
        page_addr++;
        offset += write_len;
        remaining -= write_len;
    }

    // Full pages
    while (remaining >= W25QXX_PAGE_SIZE)
    {
        w25qxx_write_page(dev, page_addr, buffer + offset, W25QXX_PAGE_SIZE);
        page_addr++;
        offset += W25QXX_PAGE_SIZE;
        remaining -= W25QXX_PAGE_SIZE;
    }

    // Last page (may be partial)
    if (remaining > 0) {
        w25qxx_write_page(dev, page_addr, buffer + offset, remaining);
    }
}

// ============================================================================
// Erase Operations
// ============================================================================

void w25qxx_erase_sector(w25qxx_t *dev, uint32_t sector_addr)
{
    uint32_t addr = sector_addr * W25QXX_SECTOR_SIZE;

    w25qxx_write_enable(dev);
    w25qxx_send_cmd_addr(dev, W25QXX_CMD_SECTOR_ERASE_4K, addr);
    w25qxx_wait_busy(dev);
}

void w25qxx_erase_block_32k(w25qxx_t *dev, uint32_t block_addr)
{
    uint32_t addr = block_addr * W25QXX_BLOCK_SIZE_32K;

    w25qxx_write_enable(dev);
    w25qxx_send_cmd_addr(dev, W25QXX_CMD_BLOCK_ERASE_32K, addr);
    w25qxx_wait_busy(dev);
}

void w25qxx_erase_block_64k(w25qxx_t *dev, uint32_t block_addr)
{
    uint32_t addr = block_addr * W25QXX_BLOCK_SIZE_64K;

    w25qxx_write_enable(dev);
    w25qxx_send_cmd_addr(dev, W25QXX_CMD_BLOCK_ERASE_64K, addr);
    w25qxx_wait_busy(dev);
}

void w25qxx_erase_chip(w25qxx_t *dev)
{
    w25qxx_write_enable(dev);
    w25qxx_send_cmd(dev, W25QXX_CMD_CHIP_ERASE);
    w25qxx_wait_busy(dev);
}

// ============================================================================
// Power Management
// ============================================================================

void w25qxx_power_down(w25qxx_t *dev)
{
    w25qxx_send_cmd(dev, W25QXX_CMD_POWER_DOWN);
}

void w25qxx_wake_up(w25qxx_t *dev)
{
    w25qxx_send_cmd(dev, W25QXX_CMD_RELEASE_POWER_DOWN);
    HAL_Delay(1);
}

// ============================================================================
// Utility Functions
// ============================================================================

uint32_t w25qxx_page_to_sector(uint32_t page) {
    return page / (W25QXX_SECTOR_SIZE / W25QXX_PAGE_SIZE);
}

uint32_t w25qxx_page_to_block(uint32_t page) {
    return page / (W25QXX_BLOCK_SIZE_64K / W25QXX_PAGE_SIZE);
}

uint32_t w25qxx_sector_to_block(uint32_t sector) {
    return sector / (W25QXX_BLOCK_SIZE_64K / W25QXX_SECTOR_SIZE);
}

uint32_t w25qxx_sector_to_page(uint32_t sector) {
    return sector * (W25QXX_SECTOR_SIZE / W25QXX_PAGE_SIZE);
}
