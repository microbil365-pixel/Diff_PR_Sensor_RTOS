// flash_asset.c - External Flash Asset Management Implementation

#include "flash_asset.h"
#include <string.h>
#include <stdlib.h>

// ============================================================================
// CRC32 Table (for checksum calculation)
// ============================================================================
static const uint32_t crc32_table[256] = {
    0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA, 0x076DC419, 0x706AF48F,
    0xE963A535, 0x9E6495A3, 0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988,
    0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91, 0x1DB71064, 0x6AB020F2,
    0xF3B97148, 0x84BE41DE, 0x1ADAD47D, 0x6DDDE4EB, 0xF4D4B551, 0x83D385C7,
    0x136C9856, 0x646BA8C0, 0xFD62F97A, 0x8A65C9EC, 0x14015C4F, 0x63066CD9,
    0xFA0F3D63, 0x8D080DF5, 0x3B6E20C8, 0x4C69105E, 0xD56041E4, 0xA2677172,
    0x3C03E4D1, 0x4B04D447, 0xD20D85FD, 0xA50AB56B, 0x35B5A8FA, 0x42B2986C,
    0xDBBBC9D6, 0xACBCF940, 0x32D86CE3, 0x45DF5C75, 0xDCD60DCF, 0xABD13D59,
    0x26D930AC, 0x51DE003A, 0xC8D75180, 0xBFD06116, 0x21B4F4B5, 0x56B3C423,
    0xCFBA9599, 0xB8BDA50F, 0x2802B89E, 0x5F058808, 0xC60CD9B2, 0xB10BE924,
    0x2F6F7C87, 0x58684C11, 0xC1611DAB, 0xB6662D3D, 0x76DC4190, 0x01DB7106,
    0x98D220BC, 0xEFD5102A, 0x71B18589, 0x06B6B51F, 0x9FBFE4A5, 0xE8B8D433,
    0x7807C9A2, 0x0F00F934, 0x9609A88E, 0xE10E9818, 0x7F6A0DBB, 0x086D3D2D,
    0x91646C97, 0xE6635C01, 0x6B6B51F4, 0x1C6C6162, 0x856530D8, 0xF262004E,
    0x6C0695ED, 0x1B01A57B, 0x8208F4C1, 0xF50FC457, 0x65B0D9C6, 0x12B7E950,
    0x8BBEB8EA, 0xFCB9887C, 0x62DD1DDF, 0x15DA2D49, 0x8CD37CF3, 0xFBD44C65,
    0x4DB26158, 0x3AB551CE, 0xA3BC0074, 0xD4BB30E2, 0x4ADFA541, 0x3DD895D7,
    0xA4D1C46D, 0xD3D6F4FB, 0x4369E96A, 0x346ED9FC, 0xAD678846, 0xDA60B8D0,
    0x44042D73, 0x33031DE5, 0xAA0A4C5F, 0xDD0D7CC9, 0x5005713C, 0x270241AA,
    0xBE0B1010, 0xC90C2086, 0x5768B525, 0x206F85B3, 0xB966D409, 0xCE61E49F,
    0x5EDEF90E, 0x29D9C998, 0xB0D09822, 0xC7D7A8B4, 0x59B33D17, 0x2EB40D81,
    0xB7BD5C3B, 0xC0BA6CAD, 0xEDB88320, 0x9ABFB3B6, 0x03B6E20C, 0x74B1D29A,
    0xEAD54739, 0x9DD277AF, 0x04DB2615, 0x73DC1683, 0xE3630B12, 0x94643B84,
    0x0D6D6A3E, 0x7A6A5AA8, 0xE40ECF0B, 0x9309FF9D, 0x0A00AE27, 0x7D079EB1,
    0xF00F9344, 0x8708A3D2, 0x1E01F268, 0x6906C2FE, 0xF762575D, 0x806567CB,
    0x196C3671, 0x6E6B06E7, 0xFED41B76, 0x89D32BE0, 0x10DA7A5A, 0x67DD4ACC,
    0xF9B9DF6F, 0x8EBEEFF9, 0x17B7BE43, 0x60B08ED5, 0xD6D6A3E8, 0xA1D1937E,
    0x38D8C2C4, 0x4FDFF252, 0xD1BB67F1, 0xA6BC5767, 0x3FB506DD, 0x48B2364B,
    0xD80D2BDA, 0xAF0A1B4C, 0x36034AF6, 0x41047A60, 0xDF60EFC3, 0xA867DF55,
    0x316E8EEF, 0x4669BE79, 0xCB61B38C, 0xBC66831A, 0x256FD2A0, 0x5268E236,
    0xCC0C7795, 0xBB0B4703, 0x220216B9, 0x5505262F, 0xC5BA3BBE, 0xB2BD0B28,
    0x2BB45A92, 0x5CB36A04, 0xC2D7FFA7, 0xB5D0CF31, 0x2CD99E8B, 0x5BDEAE1D,
    0x9B64C2B0, 0xEC63F226, 0x756AA39C, 0x026D930A, 0x9C0906A9, 0xEB0E363F,
    0x72076785, 0x05005713, 0x95BF4A82, 0xE2B87A14, 0x7BB12BAE, 0x0CB61B38,
    0x92D28E9B, 0xE5D5BE0D, 0x7CDCEFB7, 0x0BDBDF21, 0x86D3D2D4, 0xF1D4E242,
    0x68DDB3F8, 0x1FDA836E, 0x81BE16CD, 0xF6B9265B, 0x6FB077E1, 0x18B74777,
    0x88085AE6, 0xFF0F6A70, 0x66063BCA, 0x11010B5C, 0x8F659EFF, 0xF862AE69,
    0x616BFFD3, 0x166CCF45, 0xA00AE278, 0xD70DD2EE, 0x4E048354, 0x3903B3C2,
    0xA7672661, 0xD06016F7, 0x4969474D, 0x3E6E77DB, 0xAED16A4A, 0xD9D65ADC,
    0x40DF0B66, 0x37D83BF0, 0xA9BCAE53, 0xDEBB9EC5, 0x47B2CF7F, 0x30B5FFE9,
    0xBDBDF21C, 0xCABAC28A, 0x53B39330, 0x24B4A3A6, 0xBAD03605, 0xCDD70693,
    0x54DE5729, 0x23D967BF, 0xB3667A2E, 0xC4614AB8, 0x5D681B02, 0x2A6F2B94,
    0xB40BBE37, 0xC30C8EA1, 0x5A05DF1B, 0x2D02EF8D
};

// ============================================================================
// Utility Functions
// ============================================================================

uint32_t asset_calculate_checksum(const uint8_t *data, uint32_t size) {
    uint32_t crc = 0xFFFFFFFF;

    for (uint32_t i = 0; i < size; i++) {
        uint8_t index = (crc ^ data[i]) & 0xFF;
        crc = (crc >> 8) ^ crc32_table[index];
    }

    return ~crc;
}

bool asset_verify_checksum(w25qxx_t *flash, const asset_header_t *header) {
    // Allocate temporary buffer for verification
    uint8_t buffer[256];
    uint32_t remaining = header->size;
    uint32_t offset = 0;
    uint32_t crc = 0xFFFFFFFF;

    // Calculate checksum by reading data in chunks
    while (remaining > 0) {
        uint32_t chunk_size = (remaining > sizeof(buffer)) ? sizeof(buffer) : remaining;
        uint32_t addr = 0;

        // Determine partition base address
        if (header->type == ASSET_TYPE_FONT) {
            addr = FLASH_PARTITION_FONT_START;
        } else if (header->type == ASSET_TYPE_IMAGE) {
            addr = FLASH_PARTITION_IMAGE_START;
        } else {
            addr = FLASH_PARTITION_CONFIG_START;
        }

        addr += header->offset + offset;

        // Read chunk
        w25qxx_read(flash, addr, buffer, chunk_size);

        // Update CRC
        for (uint32_t i = 0; i < chunk_size; i++) {
            uint8_t index = (crc ^ buffer[i]) & 0xFF;
            crc = (crc >> 8) ^ crc32_table[index];
        }

        offset += chunk_size;
        remaining -= chunk_size;
    }

    crc = ~crc;
    return (crc == header->checksum);
}

bool asset_find_by_name(asset_table_t *table, const char *name, asset_header_t *header) {
    if (!table || !name || !header) return false;

    for (uint32_t i = 0; i < table->count; i++) {
        if (strncmp(table->assets[i].name, name, sizeof(table->assets[i].name)) == 0) {
            memcpy(header, &table->assets[i], sizeof(asset_header_t));
            return true;
        }
    }

    return false;
}

// ============================================================================
// Initialization
// ============================================================================

bool asset_manager_init(asset_manager_t *mgr, w25qxx_t *flash) {
    if (!mgr || !flash || !flash->initialized) return false;

    mgr->flash = flash;
    mgr->initialized = false;

    // Allocate memory for asset tables
    mgr->font_table = (asset_table_t *)malloc(sizeof(asset_table_t));
    mgr->image_table = (asset_table_t *)malloc(sizeof(asset_table_t));

    if (!mgr->font_table || !mgr->image_table) {
        if (mgr->font_table) free(mgr->font_table);
        if (mgr->image_table) free(mgr->image_table);
        return false;
    }

    // Read font partition table
    w25qxx_read(flash, FLASH_PARTITION_FONT_START, (uint8_t *)mgr->font_table, sizeof(asset_table_t));

    // Read image partition table
    w25qxx_read(flash, FLASH_PARTITION_IMAGE_START, (uint8_t *)mgr->image_table, sizeof(asset_table_t));

    // Verify table magic numbers
    if (mgr->font_table->magic != ASSET_TABLE_MAGIC) {
        // Font table not initialized - create empty table
        memset(mgr->font_table, 0, sizeof(asset_table_t));
        mgr->font_table->magic = ASSET_TABLE_MAGIC;
        mgr->font_table->version = 1;
    }

    if (mgr->image_table->magic != ASSET_TABLE_MAGIC) {
        // Image table not initialized - create empty table
        memset(mgr->image_table, 0, sizeof(asset_table_t));
        mgr->image_table->magic = ASSET_TABLE_MAGIC;
        mgr->image_table->version = 1;
    }

    mgr->initialized = true;
    return true;
}

void asset_manager_deinit(asset_manager_t *mgr) {
    if (!mgr) return;

    if (mgr->font_table) {
        free(mgr->font_table);
        mgr->font_table = NULL;
    }

    if (mgr->image_table) {
        free(mgr->image_table);
        mgr->image_table = NULL;
    }

    mgr->initialized = false;
}

// ============================================================================
// Font Operations
// ============================================================================

bool asset_load_font(asset_manager_t *mgr, const char *name, tFont_External *font,
                     uint8_t *cache_buffer, uint16_t cache_size) {
    if (!mgr || !mgr->initialized || !name || !font || !cache_buffer) return false;

    // Find font in table
    asset_header_t header;
    if (!asset_find_by_name(mgr->font_table, name, &header)) {
        return false;
    }

    // Verify it's a font
    if (header.type != ASSET_TYPE_FONT) {
        return false;
    }

    // Calculate font address
    font->font_addr = FLASH_PARTITION_FONT_START + header.offset;
    font->flash = mgr->flash;
    font->cache_buffer = cache_buffer;
    font->cache_size = cache_size;

    // Read font header
    w25qxx_read(mgr->flash, font->font_addr, (uint8_t *)&font->header, sizeof(tFont_External_Header));

    return true;
}

void asset_unload_font(tFont_External *font) {
    if (!font) return;

    font->flash = NULL;
    font->font_addr = 0;
    font->cache_buffer = NULL;
    font->cache_size = 0;
}

bool asset_get_external_char(tFont_External *font, char c, tChar_External *ch) {
    if (!font || !font->flash || !ch) return false;

    // Calculate character array address
    uint32_t chars_addr = font->font_addr + font->header.chars_offset;

    // Search for character (linear search through character array)
    for (int i = 0; i < font->header.length; i++) {
        uint32_t char_addr = chars_addr + (i * sizeof(tChar_External));

        // Read character entry
        w25qxx_read(font->flash, char_addr, (uint8_t *)ch, sizeof(tChar_External));

        // Check if this is the character we're looking for
        if (ch->code == (long int)c) {
            return true;
        }
    }

    return false;
}

bool asset_load_char_image(tFont_External *font, const tChar_External *ch,
                           uint8_t *buffer, uint16_t buffer_size) {
    if (!font || !font->flash || !ch || !buffer) return false;

    // Calculate image data size
    uint32_t bytes_per_row = (ch->char_width + 7) / 8;
    uint32_t image_size = bytes_per_row * ch->char_height;

    if (image_size > buffer_size) {
        return false;
    }

    // Calculate image address
    uint32_t image_addr = font->font_addr + ch->image_offset;

    // Read image data
    w25qxx_read(font->flash, image_addr, buffer, image_size);

    return true;
}

// ============================================================================
// Image Operations
// ============================================================================

bool asset_load_image(asset_manager_t *mgr, const char *name, tImage_External *img,
                      uint8_t *cache_buffer, uint16_t cache_size) {
    if (!mgr || !mgr->initialized || !name || !img || !cache_buffer) return false;

    // Find image in table
    asset_header_t header;
    if (!asset_find_by_name(mgr->image_table, name, &header)) {
        return false;
    }

    // Verify it's an image
    if (header.type != ASSET_TYPE_IMAGE) {
        return false;
    }

    // Calculate image address
    img->image_addr = FLASH_PARTITION_IMAGE_START + header.offset;
    img->flash = mgr->flash;
    img->cache_buffer = cache_buffer;
    img->cache_size = cache_size;

    // Read image header
    w25qxx_read(mgr->flash, img->image_addr, (uint8_t *)&img->header, sizeof(tImage_External_Header));

    return true;
}

void asset_unload_image(tImage_External *img) {
    if (!img) return;

    img->flash = NULL;
    img->image_addr = 0;
    img->cache_buffer = NULL;
    img->cache_size = 0;
}

bool asset_read_image_data(tImage_External *img, uint32_t offset,
                           uint8_t *buffer, uint16_t len) {
    if (!img || !img->flash || !buffer) return false;

    // Check bounds
    if (offset + len > img->header.data_size) {
        return false;
    }

    // Calculate data address
    uint32_t data_addr = img->image_addr + img->header.data_offset + offset;

    // Read data
    w25qxx_read(img->flash, data_addr, buffer, len);

    return true;
}

// ============================================================================
// Asset Table Management
// ============================================================================

bool asset_create_table(asset_manager_t *mgr, asset_type_t type) {
    if (!mgr || !mgr->initialized) return false;

    asset_table_t *table = NULL;
    uint32_t partition_start = 0;

    // Select partition
    if (type == ASSET_TYPE_FONT) {
        table = mgr->font_table;
        partition_start = FLASH_PARTITION_FONT_START;
    } else if (type == ASSET_TYPE_IMAGE) {
        table = mgr->image_table;
        partition_start = FLASH_PARTITION_IMAGE_START;
    } else {
        return false;
    }

    // Initialize table
    memset(table, 0, sizeof(asset_table_t));
    table->magic = ASSET_TABLE_MAGIC;
    table->version = 1;
    table->count = 0;

    // Erase first sector of partition
    uint32_t sector_addr = partition_start / W25QXX_SECTOR_SIZE;
    w25qxx_erase_sector(mgr->flash, sector_addr);

    // Write table to flash
    w25qxx_write(mgr->flash, partition_start, (uint8_t *)table, sizeof(asset_table_t));

    return true;
}

bool asset_add_entry(asset_manager_t *mgr, asset_type_t type, const asset_header_t *header) {
    if (!mgr || !mgr->initialized || !header) return false;

    asset_table_t *table = NULL;
    uint32_t partition_start = 0;

    // Select partition
    if (type == ASSET_TYPE_FONT) {
        table = mgr->font_table;
        partition_start = FLASH_PARTITION_FONT_START;
    } else if (type == ASSET_TYPE_IMAGE) {
        table = mgr->image_table;
        partition_start = FLASH_PARTITION_IMAGE_START;
    } else {
        return false;
    }

    // Check if table is full
    if (table->count >= MAX_ASSETS_PER_PARTITION) {
        return false;
    }

    // Add entry
    memcpy(&table->assets[table->count], header, sizeof(asset_header_t));
    table->count++;

    // Update table in flash
    // Erase first sector
    uint32_t sector_addr = partition_start / W25QXX_SECTOR_SIZE;
    w25qxx_erase_sector(mgr->flash, sector_addr);

    // Write updated table
    w25qxx_write(mgr->flash, partition_start, (uint8_t *)table, sizeof(asset_table_t));

    return true;
}

bool asset_write_data(asset_manager_t *mgr, const asset_header_t *header,
                      const uint8_t *data, uint32_t size) {
    if (!mgr || !mgr->initialized || !header || !data) return false;

    uint32_t partition_start = 0;

    // Select partition
    if (header->type == ASSET_TYPE_FONT) {
        partition_start = FLASH_PARTITION_FONT_START;
    } else if (header->type == ASSET_TYPE_IMAGE) {
        partition_start = FLASH_PARTITION_IMAGE_START;
    } else {
        return false;
    }

    // Calculate write address
    uint32_t write_addr = partition_start + header->offset;

    // Calculate sector range to erase
    uint32_t start_sector = write_addr / W25QXX_SECTOR_SIZE;
    uint32_t end_sector = (write_addr + size - 1) / W25QXX_SECTOR_SIZE;

    // Erase sectors
    for (uint32_t sector = start_sector; sector <= end_sector; sector++) {
        w25qxx_erase_sector(mgr->flash, sector);
    }

    // Write data
    w25qxx_write(mgr->flash, write_addr, (uint8_t *)data, size);

    return true;
}
