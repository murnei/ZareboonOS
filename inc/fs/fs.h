#ifndef FS_H
#define FS_H

#include "lib/stdint.h"

typedef struct {
    uint32_t start_cluster;
    uint32_t file_size;
} file_info_t;

typedef struct {
    uint8_t     name[11];
    uint8_t     attributes;
    uint8_t     reserved;
    uint8_t     created_time_ms;
    uint16_t    created_time;
    uint16_t    created_date;
    uint16_t    accessed_date;
    uint16_t    cluster_high;
    uint16_t    modified_time;
    uint16_t    modified_date;
    uint16_t    cluster_low;
    uint32_t    file_size;
} __attribute__((packed)) fat_entry_t;

typedef struct {
    bool     found;
    uint32_t clus;
    uint32_t idx;
} dir_pos_t;

#define FS_PARTITION_LBA 96

#ifndef FS_OK
#define FS_OK            0
#define FS_ERR_NOFS     -1
#define FS_ERR_EXISTS   -2
#define FS_ERR_NOTFOUND -3
#define FS_ERR_NOTDIR   -4
#define FS_ERR_NOTEMPTY -5
#define FS_ERR_NOSPACE  -6
#define FS_ERR_IO       -7
#define FS_ERR_ISDIR    -8
#define FS_ERR_DIRFULL  -9
#define FS_NOT_READY   -10
#endif

#define ATTR_DIR 0x10
#define ENTRY_DELETED 0xE5
#define ATTR_LONG_NAME 0x0F
#define ATTR_VOLUME_ID 0x08

extern uint32_t root_cluster;

void fs_init(void);
bool fs_is_ready(void);
uint32_t fs_cluster_size(void);
uint32_t get_next_cluster(uint32_t cluster);
uint32_t find_free_cluster(void);
bool fat_set_entry(uint32_t cluster, uint32_t value);
void free_cluster_chain(uint32_t clus);

void read_cluster(uint32_t cluster, uint8_t* buffer);
bool write_cluster(uint32_t cluster, const uint8_t* buffer);

void scan_dir(uint32_t dir_clus, const uint8_t target[11], dir_pos_t* hit, dir_pos_t* slot, fat_entry_t* hit_entry);
bool store_entry(const dir_pos_t* pos, const uint8_t* name, uint32_t first, uint32_t size);
int alloc_and_write(uint32_t prev, const char* data, uint32_t size, uint32_t* first_out);

#endif
