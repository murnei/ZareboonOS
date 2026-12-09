#include "lib/stdint.h"
#include "lib/stdio.h"
#include "drivers/disk.h"
#include "fs/fs.h"
#include "fs/fat_name.h"

static uint16_t bytes_per_sec = 0;
static uint8_t  sec_per_clus = 0;
static uint16_t reserved_sectors = 0;
static uint8_t  num_fats = 0;
static uint32_t fat_size_32 = 0;
uint32_t root_cluster = 0;
static uint32_t data_sec = 0;
static uint32_t total_clusters = 0;
static uint32_t partition_lba = 0;
static bool fs_ready = false;

static uint8_t sector_buffer[512];
static uint8_t io_buf[16384];

void fs_init(void) {
    disk_init();
    partition_lba = FS_PARTITION_LBA;

    if (!disk_read_sector(partition_lba, sector_buffer)) {
        print("\nDISK_READ_FAILED [%s]\n", disk_name());
        fs_ready = false;
        return;
    }

    bytes_per_sec    = *(uint16_t*)(sector_buffer + 0x0B);
    sec_per_clus     = *(uint8_t*)(sector_buffer + 0x0D);
    reserved_sectors = *(uint16_t*)(sector_buffer + 0x0E);
    num_fats         = *(uint8_t*)(sector_buffer + 0x10);
    fat_size_32      = *(uint32_t*)(sector_buffer + 0x24);
    root_cluster     = *(uint32_t*)(sector_buffer + 0x2C);

    if (bytes_per_sec != 512 || sec_per_clus == 0) {
        print("\nFS_INIT_FAILED bps=%d spc=%d b0=%d\n", (int)bytes_per_sec, (int)sec_per_clus, (int)sector_buffer[0]);
        fs_ready = false;
        return;
    }

    uint32_t total_sectors = *(uint16_t*)(sector_buffer + 0x13);
    if (total_sectors == 0)
        total_sectors = *(uint32_t*)(sector_buffer + 0x20);

    data_sec = reserved_sectors + (num_fats * fat_size_32);
    total_clusters = (total_sectors - data_sec) / sec_per_clus;

    fs_ready = true;
}

bool fs_is_ready(void) {
    return fs_ready;
}

uint32_t fs_cluster_size(void) {
    return (uint32_t)bytes_per_sec * (uint32_t)sec_per_clus;
}

static uint32_t calculate_LBA(uint32_t cluster) {
    return partition_lba + data_sec + (cluster - 2) * sec_per_clus;
}

void read_cluster(uint32_t cluster, uint8_t* buffer) {
    if (!fs_ready) return;

    uint32_t start_lba = calculate_LBA(cluster);
    for (uint8_t i = 0; i < sec_per_clus; i++) {
        disk_read_sector(start_lba + i, buffer + (i * 512));
    }
}

bool write_cluster(uint32_t cluster, const uint8_t* buffer) {
    if (!fs_ready) return false;

    uint32_t start_lba = calculate_LBA(cluster);
    for (uint8_t i = 0; i < sec_per_clus; i++) {
        if (!disk_write_sector(start_lba + i, buffer + (i * 512))) return false;
    }
    return true;
}

uint32_t get_next_cluster(uint32_t cluster) {
    if (!fs_ready || bytes_per_sec == 0) {
        return 0x0FFFFFFF;
    }

    uint32_t fat_offset = cluster * 4;
    uint32_t fat_sector = partition_lba + reserved_sectors + (fat_offset / bytes_per_sec);
    uint32_t ent_offset = fat_offset % bytes_per_sec;

    static uint8_t fat_buffer[512];
    disk_read_sector(fat_sector, fat_buffer);

    uint32_t next_cluster = *(uint32_t*)&fat_buffer[ent_offset];
    return next_cluster & 0x0FFFFFFF;
}

uint32_t find_free_cluster(void) {
    if (!fs_ready || bytes_per_sec == 0) return 0x0FFFFFFF;

    static uint8_t fat_buf[512];
    uint32_t entries_per_sector = bytes_per_sec / 4;
    uint32_t max_cluster = total_clusters + 2;

    for (uint32_t s = 0; s < fat_size_32; s++) {
        if (!disk_read_sector(partition_lba + reserved_sectors + s, fat_buf))
            return 0x0FFFFFFF;

        uint32_t* fat = (uint32_t*)fat_buf;

        for (uint32_t i = 0; i < entries_per_sector; i++) {
            uint32_t cluster = s * entries_per_sector + i;

            if (cluster < 2) continue;
            if (cluster >= max_cluster) return 0x0FFFFFFF;

            if ((fat[i] & 0x0FFFFFFF) == 0) {
                return cluster;
            }
        }
    }

    return 0x0FFFFFFF;
}

bool fat_set_entry(uint32_t cluster, uint32_t value) {
    if (!fs_ready) return false;

    static uint8_t fat_buf[512];
    uint32_t fat_offset = cluster * 4;
    uint32_t sector_in_fat = fat_offset / bytes_per_sec;
    uint32_t ent_offset = fat_offset % bytes_per_sec;

    for (uint8_t f = 0; f < num_fats; f++) {
        uint32_t lba = partition_lba + reserved_sectors + f * fat_size_32 + sector_in_fat;

        if (!disk_read_sector(lba, fat_buf)) return false;

        uint32_t* entry = (uint32_t*)&fat_buf[ent_offset];
        *entry = (*entry & 0xF0000000) | (value & 0x0FFFFFFF);

        if (!disk_write_sector(lba, fat_buf)) return false;
    }
    return true;
}

void free_cluster_chain(uint32_t clus) {
    while (clus >= 2 && clus < 0x0FFFFFF8) {
        uint32_t next = get_next_cluster(clus);
        fat_set_entry(clus, 0);
        clus = next;
    }
}

void scan_dir(uint32_t dir_clus, const uint8_t target[11], dir_pos_t* hit, dir_pos_t* slot, fat_entry_t* hit_entry) {
    hit->found = false;
    slot->found = false;

    uint32_t clus = dir_clus;
    uint32_t per_clus = fs_cluster_size() / 32;

    while (clus >= 2 && clus < 0x0FFFFFF8) {
        read_cluster(clus, io_buf);
        fat_entry_t* e = (fat_entry_t*)io_buf;

        for (uint32_t i = 0; i < per_clus; i++) {
            uint8_t first = e[i].name[0];

            if (first == 0x00 || first == 0xE5) {
                if (!slot->found) {
                    slot->found = true;
                    slot->clus = clus;
                    slot->idx = i;
                }
                if (first == 0x00) return;
                continue;
            }
            if (e[i].attributes == ATTR_LONG_NAME) continue;
            if (e[i].attributes & ATTR_VOLUME_ID) continue;

            if (fat_name_equal(e[i].name, target)) {
                hit->found = true;
                hit->clus = clus;
                hit->idx = i;
                *hit_entry = e[i];
                return;
            }
        }
        clus = get_next_cluster(clus);
    }
}

bool store_entry(const dir_pos_t* pos, const uint8_t* name, uint32_t first, uint32_t size) {
    read_cluster(pos->clus, io_buf);
    fat_entry_t* e = &((fat_entry_t*)io_buf)[pos->idx];

    if (name) {
        uint8_t* raw = (uint8_t*)e;
        for (int b = 0; b < 32; b++) raw[b] = 0;
        for (int b = 0; b < 11; b++) e->name[b] = name[b];
        e->attributes = 0x20;
    }

    e->cluster_high = (uint16_t)(first >> 16);
    e->cluster_low  = (uint16_t)(first & 0xFFFF);
    e->file_size    = size;

    return write_cluster(pos->clus, io_buf);
}

int alloc_and_write(uint32_t prev, const char* data, uint32_t size, uint32_t* first_out) {
    uint32_t cb = fs_cluster_size();
    *first_out = 0;

    while (size > 0) {
        uint32_t c = find_free_cluster();
        if (c == 0x0FFFFFFF) return FS_ERR_NOSPACE;

        if (!fat_set_entry(c, 0x0FFFFFFF)) return FS_ERR_IO;

        if (prev != 0) {
            if (!fat_set_entry(prev, c)) {
                fat_set_entry(c, 0);
                return FS_ERR_IO;
            }
        }
        if (*first_out == 0) *first_out = c;

        uint32_t n = (size < cb) ? size : cb;
        for (uint32_t i = 0; i < cb; i++) io_buf[i] = (i < n) ? (uint8_t)data[i] : 0;

        if (!write_cluster(c, io_buf)) return FS_ERR_IO;

        data += n;
        size -= n;
        prev = c;
    }
    return FS_OK;
}
