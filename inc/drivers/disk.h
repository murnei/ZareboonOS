#ifndef DISK_H
#define DISK_H

#include "lib/stdint.h"

typedef enum {
    DISK_TYPE_NONE = 0,
    DISK_TYPE_NVME,
    DISK_TYPE_ATA
} disk_type_t;

typedef enum {
    DISK_OP_READ = 0,
    DISK_OP_WRITE = 1
} disk_op_t;

typedef struct {
    const char* name;
    disk_type_t type;
    bool (*read)(uint32_t lba, void* buffer);
    bool (*write)(uint32_t lba, const void* buffer);
} disk_driver_t;

disk_type_t disk_detect(void);
disk_type_t disk_init(void);
disk_type_t disk_get_type(void);
const char* disk_name(void);

bool disk_perform_action(disk_op_t op, uint32_t lba, void* buffer);
bool disk_read_sector(uint32_t lba, void* buffer);
bool disk_write_sector(uint32_t lba, const void* buffer);

#endif
