// flash_asset.h - External Flash Asset Management System
// Supports fonts and images stored in W25Qxx SPI Flash

#ifndef FLASH_ASSET_H
#define FLASH_ASSET_H

#include <stdint.h>
#include <stdbool.h>
#include "w25qxx.h"

// ============================================================================
// Partition Layout (4MB Flash - W25Q32)
// ============================================================================
#define FLASH_PARTITION_FONT_START      0x000000    // Font area start
#define FLASH_PARTITION_FONT_SIZE       0x100000    // 1MB for fonts
#define FLASH_PARTITION_IMAGE_START     0x100000    // Image area start
#define FLASH_PARTITION_IMAGE_SIZE      0x200000    // 2MB for images
#define FLASH_PARTITION_CONFIG_START    0x300000    // Config area start
#define FLASH_PARTITION_CONFIG_SIZE     0x100000    // 1MB for config

// ============================================================================
// Asset Types
// ============================================================================
typedef enum {
    ASSET_TYPE_FONT = 0x01,
    ASSET_TYPE_IMAGE = 0x02,
    ASSET_TYPE_CONFIG = 0x03
} asset_type_t;

// ============================================================================
// Asset Header (stored in flash)
// ============================================================================
typedef struct {
    uint32_t magic;         // Magic number 0x41535354 ('ASST')
    uint8_t type;           // Asset type
    uint8_t reserved[3];
    char name[16];          // Asset name
    uint32_t size;          // Data size in bytes
    uint32_t offset;        // Offset from partition start
    uint32_t checksum;      // CRC32 checksum
} __attribute__((packed)) asset_header_t;

#define ASSET_MAGIC         0x41535354  // 'ASST'

// ============================================================================
// External Font Support
// ============================================================================
// External font character (stored in flash)
typedef struct {
    long int code;
    uint32_t image_offset;  // Offset to image data in flash
    int image_left;
    int image_top;
    int char_width;
    int char_height;
} __attribute__((packed)) tChar_External;
//} tChar_External;
// External font header (stored in flash)
typedef struct {
    int length;
    uint32_t chars_offset;  // Offset to character array in flash
} __attribute__((packed)) tFont_External_Header;

// Runtime external font structure
typedef struct {
    w25qxx_t *flash;
    uint32_t font_addr;             // Font base address in flash
    tFont_External_Header header;   // Font header
    uint8_t *cache_buffer;          // Cache for character data
    uint16_t cache_size;            // Cache buffer size
} tFont_External;

// ============================================================================
// External Image Support
// ============================================================================
typedef struct {
    uint16_t width;
    uint16_t height;
    uint32_t data_offset;   // Offset to image data in flash
    uint32_t data_size;     // Image data size
} __attribute__((packed)) tImage_External_Header;

// Runtime external image structure
typedef struct {
    w25qxx_t *flash;
    uint32_t image_addr;            // Image base address in flash
    tImage_External_Header header;  // Image header
    uint8_t *cache_buffer;          // Cache for image data
    uint16_t cache_size;            // Cache buffer size
} tImage_External;

// ============================================================================
// Asset Table (stored at partition start)
// ============================================================================
#define MAX_ASSETS_PER_PARTITION    64

typedef struct {
    uint32_t magic;                         // 0x5441424C ('TABL')
    uint32_t version;                       // Table version
    uint32_t count;                         // Number of assets
    uint32_t reserved;
    asset_header_t assets[MAX_ASSETS_PER_PARTITION];
} __attribute__((packed)) asset_table_t;

#define ASSET_TABLE_MAGIC   0x5441424C  // 'TABL'

// ============================================================================
// Asset Manager
// ============================================================================
typedef struct {
    w25qxx_t *flash;
    asset_table_t *font_table;      // Font partition table
    asset_table_t *image_table;     // Image partition table
    bool initialized;
} asset_manager_t;

// ============================================================================
// Initialization
// ============================================================================
bool asset_manager_init(asset_manager_t *mgr, w25qxx_t *flash);
void asset_manager_deinit(asset_manager_t *mgr);

// ============================================================================
// Font Operations
// ============================================================================
bool asset_load_font(asset_manager_t *mgr, const char *name, tFont_External *font,
                     uint8_t *cache_buffer, uint16_t cache_size);
void asset_unload_font(tFont_External *font);
bool asset_get_external_char(tFont_External *font, char c, tChar_External *ch);
bool asset_load_char_image(tFont_External *font, const tChar_External *ch,
                           uint8_t *buffer, uint16_t buffer_size);

// ============================================================================
// Image Operations
// ============================================================================
bool asset_load_image(asset_manager_t *mgr, const char *name, tImage_External *img,
                      uint8_t *cache_buffer, uint16_t cache_size);
void asset_unload_image(tImage_External *img);
bool asset_read_image_data(tImage_External *img, uint32_t offset,
                           uint8_t *buffer, uint16_t len);

// ============================================================================
// Utility Functions
// ============================================================================
bool asset_find_by_name(asset_table_t *table, const char *name, asset_header_t *header);
uint32_t asset_calculate_checksum(const uint8_t *data, uint32_t size);
bool asset_verify_checksum(w25qxx_t *flash, const asset_header_t *header);

// ============================================================================
// Asset Table Management (for writing tools)
// ============================================================================
bool asset_create_table(asset_manager_t *mgr, asset_type_t type);
bool asset_add_entry(asset_manager_t *mgr, asset_type_t type, const asset_header_t *header);
bool asset_write_data(asset_manager_t *mgr, const asset_header_t *header,
                      const uint8_t *data, uint32_t size);

#endif // FLASH_ASSET_H
