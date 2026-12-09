#ifndef NVME_H
#define NVME_H

#include "lib/stdint.h"

int  nvme_init(void);

bool nvme_read_sector(uint32_t lba, void* buffer);
bool nvme_write_sector(uint32_t lba, const void* buffer);

extern uint32_t nvme_last_status;
extern uint32_t nvme_block_size;

#endif
