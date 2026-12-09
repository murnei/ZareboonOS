#include "drivers/ata.h"
#include "drivers/disk.h"
#include "drivers/nvme.h"

static disk_type_t current_disk_type = DISK_TYPE_NONE;
static bool disk_initialized = false;

disk_type_t disk_detect(void) {
    /* First try NVMe */
    if (nvme_init() == 0) {
        current_disk_type = DISK_TYPE_NVME;
        return DISK_TYPE_NVME;
    }

    /* Fallback to ATA */
    ata_init();
    if (ata_found_index >= 0) {
        current_disk_type = DISK_TYPE_ATA;
        return DISK_TYPE_ATA;
    }

    current_disk_type = DISK_TYPE_NONE;
    return DISK_TYPE_NONE;
}

disk_type_t disk_init(void) {
    if (disk_initialized && current_disk_type != DISK_TYPE_NONE) {
        return current_disk_type;
    }

    disk_detect();
    disk_initialized = true;
    return current_disk_type;
}

disk_type_t disk_get_type(void) {
    return current_disk_type;
}

const char* disk_name(void) {
    switch (current_disk_type) {
        case DISK_TYPE_NVME: return "NVMe";
        case DISK_TYPE_ATA:  return "ATA";
        default:             return "None";
    }
}

bool disk_perform_action(disk_op_t op, uint32_t lba, void* buffer) {
    if (!disk_initialized) {
        disk_init();
    }

    switch (current_disk_type) {
        case DISK_TYPE_NVME:
            if (op == DISK_OP_READ) {
                return nvme_read_sector(lba, buffer);
            } else if (op == DISK_OP_WRITE) {
                return nvme_write_sector(lba, (const void*)buffer);
            }
            break;

        case DISK_TYPE_ATA:
            if (op == DISK_OP_READ) {
                return ata_read_sector(lba, buffer);
            } else if (op == DISK_OP_WRITE) {
                return ata_write_sector(lba, (const void*)buffer);
            }
            break;

        default:
            break;
    }

    return false;
}

bool disk_read_sector(uint32_t lba, void* buffer) {
    return disk_perform_action(DISK_OP_READ, lba, buffer);
}

bool disk_write_sector(uint32_t lba, const void* buffer) {
    return disk_perform_action(DISK_OP_WRITE, lba, (void*)buffer);
}
