#include "lib/stdint.h"
#include "lib/string.h"
#include "lib/stddef.h"
#include "fs/file.h"
#include "fs/fs.h"
#include "fs/fat_name.h"
#include "fs/directory.h"

static uint8_t file_buff[16384];

int fs_find_file_in_cluster(uint32_t cluster, const char* filename, file_info_t* out) {
    if (!fs_is_ready()) {
        return FS_NOT_READY;
    }
    if (!filename || !out) {
        return FS_ERR_NOTFOUND;
    }

    uint8_t target[11];
    format_fat_name(filename, target);

    uint32_t cur_clus = (cluster == 0) ? fs_get_current_dir() : cluster;

    while (cur_clus >= 2 && cur_clus < 0x0FFFFFF8) {
        read_cluster(cur_clus, file_buff);
        fat_entry_t* entries = (fat_entry_t*)file_buff;

        uint32_t entries_per_cluster = fs_cluster_size() / 32;
        if (entries_per_cluster == 0) break;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if (entries[i].name[0] == 0x00) return FS_ERR_NOTFOUND;
            if (entries[i].name[0] == ENTRY_DELETED) continue;
            if (entries[i].attributes == ATTR_LONG_NAME) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;
            if (entries[i].attributes & ATTR_DIR) continue;

            if (fat_name_equal(entries[i].name, target)) {
                out->start_cluster = ((uint32_t)entries[i].cluster_high << 16) | entries[i].cluster_low;
                out->file_size = entries[i].file_size;
                return FS_OK;
            }
        }

        cur_clus = get_next_cluster(cur_clus);
    }

    return FS_ERR_NOTFOUND;
}

int fs_find_file(const char* filename, file_info_t* out) {
    if (!fs_is_ready()) {
        return FS_NOT_READY;
    }
    if (!filename || !out) {
        return FS_ERR_NOTFOUND;
    }

    char dir_part[256];
    char file_part[64];
    fs_split_path(filename, dir_part, file_part);

    if (file_part[0] == '\0') {
        return FS_ERR_ISDIR;
    }

    uint32_t dir_clus;
    int err = fs_resolve_path_to_cluster(dir_part, &dir_clus);
    if (err != FS_OK) {
        return err;
    }

    return fs_find_file_in_cluster(dir_clus, file_part, out);
}

uint32_t fs_read_file(const file_info_t* info, uint8_t* dest, uint32_t max_size) {
    if (!fs_is_ready()) return 0;

    uint32_t cluster = info->start_cluster;
    uint32_t bytes_left = (info->file_size < max_size) ? info->file_size : max_size;
    uint32_t total_read = 0;
    uint32_t cluster_bytes = fs_cluster_size();

    while (cluster >= 2 && cluster < 0x0FFFFFF8 && bytes_left > 0) {
        read_cluster(cluster, file_buff);

        uint32_t to_copy = (bytes_left < cluster_bytes) ? bytes_left : cluster_bytes;
        for (uint32_t i = 0; i < to_copy; i++) {
            dest[total_read + i] = file_buff[i];
        }

        total_read += to_copy;
        bytes_left -= to_copy;
        cluster = get_next_cluster(cluster);
    }

    return total_read;
}

int32_t sys_read_file(const char* name, char* buffer, uint32_t size) {
    file_info_t info;

    int err = fs_find_file(name, &info);
    if (err != FS_OK) return err;

    return (int32_t)fs_read_file(&info, (uint8_t*)buffer, size);
}

int remove_file(const char* name) {
    if (!fs_is_ready()) return FS_NOT_READY;
    if (!name) return FS_ERR_NOTFOUND;

    char dir_part[256];
    char file_part[64];
    fs_split_path(name, dir_part, file_part);

    if (file_part[0] == '\0') return FS_ERR_ISDIR;

    uint32_t dir_clus;
    int err = fs_resolve_path_to_cluster(dir_part, &dir_clus);
    if (err != FS_OK) return err;

    uint8_t target[11];
    format_fat_name(file_part, target);

    uint32_t per_clus = fs_cluster_size() / 32;

    while (dir_clus >= 2 && dir_clus < 0x0FFFFFF8) {
        read_cluster(dir_clus, file_buff);
        fat_entry_t* entries = (fat_entry_t*)file_buff;

        for (uint32_t i = 0; i < per_clus; i++) {
            uint32_t clus = ((uint32_t)entries[i].cluster_high << 16) | entries[i].cluster_low;

            if (entries[i].name[0] == 0x00) return FS_ERR_NOTFOUND;
            if (entries[i].name[0] == ENTRY_DELETED) continue;
            if (entries[i].attributes == ATTR_LONG_NAME) continue;
            if (entries[i].attributes & ATTR_DIR) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;

            if (fat_name_equal(entries[i].name, target)) {
                entries[i].name[0] = ENTRY_DELETED;
                write_cluster(dir_clus, file_buff);

                free_cluster_chain(clus);
                return FS_OK;
            }
        }

        dir_clus = get_next_cluster(dir_clus);
    }

    return FS_ERR_NOTFOUND;
}

int fs_create_file(const char* name) {
    if (!fs_is_ready()) return FS_ERR_NOFS;

    uint8_t target[11];
    format_fat_name(name, target);

    dir_pos_t hit, slot;
    fat_entry_t he;
    scan_dir(fs_get_current_dir(), target, &hit, &slot, &he);

    if (hit.found) return FS_ERR_EXISTS;
    if (!slot.found) return FS_ERR_DIRFULL;

    return store_entry(&slot, target, 0, 0) ? FS_OK : FS_ERR_IO;
}

int fs_write_file(const char* name, const char* data, uint32_t size) {
    if (!fs_is_ready()) return FS_ERR_NOFS;

    uint8_t target[11];
    format_fat_name(name, target);

    dir_pos_t hit, slot, pos;
    fat_entry_t he;
    scan_dir(fs_get_current_dir(), target, &hit, &slot, &he);

    if (hit.found) {
        if (he.attributes & ATTR_DIR) return FS_ERR_ISDIR;

        pos = hit;
        uint32_t old = ((uint32_t)he.cluster_high << 16) | he.cluster_low;

        if (!store_entry(&pos, 0, 0, 0)) return FS_ERR_IO;
        free_cluster_chain(old);
    } else {
        if (!slot.found) return FS_ERR_DIRFULL;

        pos = slot;
        if (!store_entry(&pos, target, 0, 0)) return FS_ERR_IO;
    }

    uint32_t first = 0;
    int r = alloc_and_write(0, data, size, &first);
    if (r != FS_OK) {
        free_cluster_chain(first);
        return r;
    }

    return store_entry(&pos, 0, first, size) ? FS_OK : FS_ERR_IO;
}

int fs_append_file(const char* name, const char* data, uint32_t size) {
    if (!fs_is_ready()) return FS_ERR_NOFS;

    uint8_t target[11];
    format_fat_name(name, target);

    dir_pos_t hit, slot;
    fat_entry_t he;
    scan_dir(fs_get_current_dir(), target, &hit, &slot, &he);

    if (!hit.found) return fs_write_file(name, data, size);
    if (he.attributes & ATTR_DIR) return FS_ERR_ISDIR;
    if (size == 0) return FS_OK;

    uint32_t first = ((uint32_t)he.cluster_high << 16) | he.cluster_low;
    if (first == 0) return fs_write_file(name, data, size);

    uint32_t cb = fs_cluster_size();
    uint32_t old_size = he.file_size;

    uint32_t last = first, count = 1;
    for (;;) {
        uint32_t next = get_next_cluster(last);
        if (next < 2 || next >= 0x0FFFFFF8) break;
        last = next;
        count++;
    }

    uint32_t before_last = (count - 1) * cb;
    uint32_t used = (old_size > before_last) ? (old_size - before_last) : 0;
    if (used > cb) used = cb;

    uint32_t fill = cb - used;
    if (fill > size) fill = size;

    if (fill > 0) {
        read_cluster(last, file_buff);
        for (uint32_t i = 0; i < fill; i++) file_buff[used + i] = (uint8_t)data[i];
        if (!write_cluster(last, file_buff)) return FS_ERR_IO;
    }

    uint32_t rest = size - fill;
    if (rest > 0) {
        uint32_t new_first = 0;
        int r = alloc_and_write(last, data + fill, rest, &new_first);
        if (r != FS_OK) {
            fat_set_entry(last, 0x0FFFFFFF);
            free_cluster_chain(new_first);
            return r;
        }
    }

    return store_entry(&hit, 0, first, old_size + size) ? FS_OK : FS_ERR_IO;
}

int move_file(const char* src_path, const char* dst_path) {
    if (!fs_is_ready()) return FS_NOT_READY;
    if (!src_path || !dst_path) return FS_ERR_NOTFOUND;

    char src_dir[256];
    char src_file[64];
    fs_split_path(src_path, src_dir, src_file);
    if (src_file[0] == '\0') return FS_ERR_ISDIR;

    uint32_t src_dir_clus;
    int err = fs_resolve_path_to_cluster(src_dir, &src_dir_clus);
    if (err != FS_OK) return err;

    uint8_t src_target[11];
    format_fat_name(src_file, src_target);

    dir_pos_t src_hit, src_slot;
    fat_entry_t src_entry;
    scan_dir(src_dir_clus, src_target, &src_hit, &src_slot, &src_entry);

    if (!src_hit.found) return FS_ERR_NOTFOUND;
    if (src_entry.attributes & ATTR_DIR) return FS_ERR_ISDIR;

    uint32_t dst_dir_clus;
    char dst_file[64];

    if (fs_resolve_path_to_cluster(dst_path, &dst_dir_clus) == FS_OK) {
        strcpy(dst_file, src_file);
    } else {
        char dst_dir[256];
        fs_split_path(dst_path, dst_dir, dst_file);
        if (dst_file[0] == '\0') {
            strcpy(dst_file, src_file);
        }
        err = fs_resolve_path_to_cluster(dst_dir, &dst_dir_clus);
        if (err != FS_OK) return err;
    }

    uint8_t dst_target[11];
    format_fat_name(dst_file, dst_target);

    if (src_dir_clus == dst_dir_clus) {
        if (fat_name_equal(src_target, dst_target)) {
            return FS_OK;
        }

        dir_pos_t dst_hit, dst_slot_unused;
        fat_entry_t dst_entry;
        scan_dir(src_dir_clus, dst_target, &dst_hit, &dst_slot_unused, &dst_entry);
        if (dst_hit.found) return FS_ERR_EXISTS;

        read_cluster(src_hit.clus, file_buff);
        fat_entry_t* e = &((fat_entry_t*)file_buff)[src_hit.idx];
        for (int i = 0; i < 11; i++) {
            e->name[i] = dst_target[i];
        }

        return write_cluster(src_hit.clus, file_buff) ? FS_OK : FS_ERR_IO;
    }

    dir_pos_t dst_hit, dst_slot;
    fat_entry_t dst_entry;
    scan_dir(dst_dir_clus, dst_target, &dst_hit, &dst_slot, &dst_entry);

    if (dst_hit.found) return FS_ERR_EXISTS;
    if (!dst_slot.found) return FS_ERR_DIRFULL;

    read_cluster(dst_slot.clus, file_buff);
    fat_entry_t* dst_e = &((fat_entry_t*)file_buff)[dst_slot.idx];
    *dst_e = src_entry;
    for (int i = 0; i < 11; i++) {
        dst_e->name[i] = dst_target[i];
    }

    if (!write_cluster(dst_slot.clus, file_buff)) return FS_ERR_IO;

    read_cluster(src_hit.clus, file_buff);
    fat_entry_t* src_e = &((fat_entry_t*)file_buff)[src_hit.idx];
    src_e->name[0] = ENTRY_DELETED;

    if (!write_cluster(src_hit.clus, file_buff)) return FS_ERR_IO;

    return FS_OK;
}

int rename_file(const char* old_name, const char* new_name) {
    if (!fs_is_ready()) return FS_NOT_READY;
    if (!old_name || !new_name) return FS_ERR_NOTFOUND;

    char src_dir[256];
    char src_file[64];
    fs_split_path(old_name, src_dir, src_file);
    if (src_file[0] == '\0') return FS_ERR_ISDIR;

    uint32_t src_dir_clus;
    int err = fs_resolve_path_to_cluster(src_dir, &src_dir_clus);
    if (err != FS_OK) return err;

    uint8_t src_target[11];
    format_fat_name(src_file, src_target);

    dir_pos_t src_hit, src_slot;
    fat_entry_t src_entry;
    scan_dir(src_dir_clus, src_target, &src_hit, &src_slot, &src_entry);

    if (!src_hit.found) return FS_ERR_NOTFOUND;
    if (src_entry.attributes & ATTR_DIR) return FS_ERR_ISDIR;

    char dst_dir[256];
    char dst_file[64];
    fs_split_path(new_name, dst_dir, dst_file);
    if (dst_file[0] == '\0') return FS_ERR_NOTFOUND;

    uint32_t dst_dir_clus;
    if (dst_dir[0] == '\0') {
        dst_dir_clus = src_dir_clus;
    } else {
        err = fs_resolve_path_to_cluster(dst_dir, &dst_dir_clus);
        if (err != FS_OK) return err;
    }

    if (dst_dir_clus != src_dir_clus) {
        return move_file(old_name, new_name);
    }

    uint8_t dst_target[11];
    format_fat_name(dst_file, dst_target);

    if (fat_name_equal(src_target, dst_target)) {
        return FS_OK;
    }

    dir_pos_t dst_hit, dst_slot_unused;
    fat_entry_t dst_entry;
    scan_dir(src_dir_clus, dst_target, &dst_hit, &dst_slot_unused, &dst_entry);
    if (dst_hit.found) return FS_ERR_EXISTS;

    read_cluster(src_hit.clus, file_buff);
    fat_entry_t* e = &((fat_entry_t*)file_buff)[src_hit.idx];
    for (int i = 0; i < 11; i++) {
        e->name[i] = dst_target[i];
    }

    return write_cluster(src_hit.clus, file_buff) ? FS_OK : FS_ERR_IO;
}

int copy_file(const char* src_path, const char* dst_path) {
    if (!fs_is_ready()) return FS_NOT_READY;
    if (!src_path || !dst_path) return FS_ERR_NOTFOUND;

    char src_dir[256];
    char src_file[64];
    fs_split_path(src_path, src_dir, src_file);
    if (src_file[0] == '\0') return FS_ERR_ISDIR;

    uint32_t src_dir_clus;
    int err = fs_resolve_path_to_cluster(src_dir, &src_dir_clus);
    if (err != FS_OK) return err;

    uint8_t src_target[11];
    format_fat_name(src_file, src_target);

    dir_pos_t src_hit, src_slot;
    fat_entry_t src_entry;
    scan_dir(src_dir_clus, src_target, &src_hit, &src_slot, &src_entry);

    if (!src_hit.found) return FS_ERR_NOTFOUND;
    if (src_entry.attributes & ATTR_DIR) return FS_ERR_ISDIR;

    uint32_t dst_dir_clus;
    char dst_file[64];

    if (fs_resolve_path_to_cluster(dst_path, &dst_dir_clus) == FS_OK) {
        strcpy(dst_file, src_file);
    } else {
        char dst_dir[256];
        fs_split_path(dst_path, dst_dir, dst_file);
        if (dst_file[0] == '\0') {
            strcpy(dst_file, src_file);
        }
        err = fs_resolve_path_to_cluster(dst_dir, &dst_dir_clus);
        if (err != FS_OK) return err;
    }

    uint8_t dst_target[11];
    format_fat_name(dst_file, dst_target);

    if (src_dir_clus == dst_dir_clus && fat_name_equal(src_target, dst_target)) {
        return FS_ERR_EXISTS;
    }

    dir_pos_t dst_hit, dst_slot;
    fat_entry_t dst_entry;
    scan_dir(dst_dir_clus, dst_target, &dst_hit, &dst_slot, &dst_entry);

    if (dst_hit.found) return FS_ERR_EXISTS;
    if (!dst_slot.found) return FS_ERR_DIRFULL;

    uint32_t src_start = ((uint32_t)src_entry.cluster_high << 16) | src_entry.cluster_low;
    uint32_t file_size = src_entry.file_size;
    uint32_t dst_start = 0;

    if (src_start >= 2 && file_size > 0) {
        uint32_t src_curr = src_start;
        uint32_t prev_curr = 0;

        while (src_curr >= 2 && src_curr < 0x0FFFFFF8) {
            uint32_t new_curr = find_free_cluster();
            if (new_curr == 0x0FFFFFFF) {
                if (dst_start != 0) free_cluster_chain(dst_start);
                return FS_ERR_NOSPACE;
            }

            if (!fat_set_entry(new_curr, 0x0FFFFFFF)) {
                if (dst_start != 0) free_cluster_chain(dst_start);
                return FS_ERR_IO;
            }

            if (prev_curr != 0) {
                if (!fat_set_entry(prev_curr, new_curr)) {
                    fat_set_entry(new_curr, 0);
                    free_cluster_chain(dst_start);
                    return FS_ERR_IO;
                }
            } else {
                dst_start = new_curr;
            }

            read_cluster(src_curr, file_buff);
            if (!write_cluster(new_curr, file_buff)) {
                free_cluster_chain(dst_start);
                return FS_ERR_IO;
            }

            prev_curr = new_curr;
            src_curr = get_next_cluster(src_curr);
        }
    }

    read_cluster(dst_slot.clus, file_buff);
    fat_entry_t* dst_e = &((fat_entry_t*)file_buff)[dst_slot.idx];
    *dst_e = src_entry;
    for (int i = 0; i < 11; i++) {
        dst_e->name[i] = dst_target[i];
    }
    dst_e->cluster_high = (uint16_t)(dst_start >> 16);
    dst_e->cluster_low  = (uint16_t)(dst_start & 0xFFFF);
    dst_e->file_size    = file_size;

    if (!write_cluster(dst_slot.clus, file_buff)) {
        if (dst_start != 0) free_cluster_chain(dst_start);
        return FS_ERR_IO;
    }

    return FS_OK;
}

int get_file_size(const char* filename, size_t* size) {
    file_info_t info;

    int err = fs_find_file(filename, &info);

    *size = info.file_size;
    return err;
}
