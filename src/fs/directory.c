#include "lib/stdio.h"
#include "lib/string.h"
#include "fs/directory.h"
#include "fs/fs.h"
#include "fs/fat_name.h"

static uint32_t current_dir_cluster = 0;
static uint8_t dir_buff[16384];
static uint8_t check_buff[16384];

uint32_t fs_get_current_dir(void) {
    if (!fs_is_ready() || current_dir_cluster == 0) return root_cluster;
    return current_dir_cluster;
}

void fs_set_current_dir(uint32_t cluster) {
    if (cluster == 0) cluster = root_cluster;
    current_dir_cluster = cluster;
}

void fs_split_path(const char* full_path, char* dir_out, char* file_out) {
    if (!full_path) {
        if (dir_out) dir_out[0] = '\0';
        if (file_out) file_out[0] = '\0';
        return;
    }

    int last_slash = -1;
    for (int i = 0; full_path[i] != '\0'; i++) {
        if (full_path[i] == '/') {
            last_slash = i;
        }
    }

    if (last_slash == -1) {
        if (dir_out) dir_out[0] = '\0';
        if (file_out) strcpy(file_out, full_path);
    } else if (last_slash == 0) {
        if (dir_out) {
            dir_out[0] = '/';
            dir_out[1] = '\0';
        }
        if (file_out) strcpy(file_out, full_path + 1);
    } else {
        if (dir_out) {
            for (int i = 0; i < last_slash; i++) {
                dir_out[i] = full_path[i];
            }
            dir_out[last_slash] = '\0';
        }
        if (file_out) strcpy(file_out, full_path + last_slash + 1);
    }
}

int fs_resolve_path_to_cluster(const char* path, uint32_t* out_cluster) {
    if (!fs_is_ready()) return FS_NOT_READY;
    if (!out_cluster) return FS_ERR_NOTFOUND;

    while (path && *path == ' ') path++;

    if (!path || path[0] == '\0') {
        *out_cluster = fs_get_current_dir();
        return FS_OK;
    }

    char parts[16][PATH_COMPONENT_SIZE];
    split_string(path, parts, '/', 16);

    uint32_t current_cluster = (path[0] == '/') ? root_cluster : fs_get_current_dir();
    if (current_cluster == 0) current_cluster = root_cluster;

    for (int i = 0; i < 16; i++) {
        if (parts[i][0] == '\0') break;

        if (parts[i][0] == '.' && parts[i][1] == '\0') {
            continue;
        }

        if (parts[i][0] == '.' && parts[i][1] == '.' && parts[i][2] == '\0') {
            if (current_cluster == root_cluster) {
                continue;
            }
        }

        file_info_t cur_file;
        int err = fs_find_dir_in_cluster(current_cluster, parts[i], &cur_file);
        if (err != FS_OK) return err;

        current_cluster = cur_file.start_cluster;
        if (current_cluster == 0) {
            current_cluster = root_cluster;
        }
    }

    *out_cluster = current_cluster;
    return FS_OK;
}

int resolve_directory(const char* path) {
    uint32_t cluster;
    int err = fs_resolve_path_to_cluster(path, &cluster);
    if (err == FS_OK) {
        fs_set_current_dir(cluster);
    }
    return err;
}

int fs_find_dir_in_cluster(uint32_t cluster, const char* filename, file_info_t* out) {
    if (!fs_is_ready()) {
        return FS_NOT_READY;
    }
    if (cluster == 0) cluster = root_cluster;

    uint8_t target[11];
    format_fat_name(filename, target);

    uint32_t cur_clus = cluster;

    while (cur_clus >= 2 && cur_clus < 0x0FFFFFF8) {
        read_cluster(cur_clus, dir_buff);
        fat_entry_t* entries = (fat_entry_t*)dir_buff;

        uint32_t entries_per_cluster = fs_cluster_size() / 32;
        if (entries_per_cluster == 0) break;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if (entries[i].name[0] == 0x00) return FS_ERR_NOTFOUND;
            if (entries[i].name[0] == ENTRY_DELETED) continue;
            if (entries[i].attributes == ATTR_LONG_NAME) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;

            if (fat_name_equal(entries[i].name, target)) {
                if (!(entries[i].attributes & ATTR_DIR)) {
                    return FS_ERR_NOTDIR;
                }
                out->start_cluster = ((uint32_t)entries[i].cluster_high << 16) | entries[i].cluster_low;
                out->file_size = entries[i].file_size;
                return FS_OK;
            }
        }

        cur_clus = get_next_cluster(cur_clus);
    }

    return FS_ERR_NOTFOUND;
}

int fs_find_dir(const char* filename, file_info_t* out) {
    return fs_find_dir_in_cluster(fs_get_current_dir(), filename, out);
}

static bool is_dot_entry(const fat_entry_t* e) {
    if (e->name[0] != '.') return false;
    if (e->name[1] == ' ') return true;
    if (e->name[1] == '.' && e->name[2] == ' ') return true;
    return false;
}

static bool dir_is_empty(uint32_t start_clus) {
    if (start_clus < 2 || start_clus >= 0x0FFFFFF8) return false;

    uint32_t clus = start_clus;
    uint32_t per_clus = fs_cluster_size() / 32;

    while (clus >= 2 && clus < 0x0FFFFFF8) {
        read_cluster(clus, check_buff);
        fat_entry_t* e = (fat_entry_t*)check_buff;

        for (uint32_t i = 0; i < per_clus; i++) {
            if (e[i].name[0] == 0x00) return true;
            if (e[i].name[0] == ENTRY_DELETED) continue;
            if (e[i].attributes == ATTR_LONG_NAME) continue;
            if (is_dot_entry(&e[i])) continue;
            return false;
        }
        clus = get_next_cluster(clus);
    }
    return true;
}

int make_dir(const char* name) {
    if (!fs_is_ready()) return FS_ERR_NOFS;

    uint32_t new_clus = find_free_cluster();

    if (new_clus == 0x0FFFFFFF) return FS_ERR_NOSPACE;
    if (!fat_set_entry(new_clus, 0x0FFFFFFF)) return FS_ERR_IO;

    uint32_t cluster_bytes = fs_cluster_size();

    for (uint32_t i = 0; i < cluster_bytes; i++)
        dir_buff[i] = 0;

    fat_entry_t* dots = (fat_entry_t*)dir_buff;

    for (int i = 0; i < 11; i++) { dots[0].name[i] = ' '; dots[1].name[i] = ' '; }
    dots[0].name[0] = '.';
    dots[1].name[0] = '.'; dots[1].name[1] = '.';

    dots[0].attributes = ATTR_DIR;
    dots[0].cluster_high = (uint16_t)(new_clus >> 16);
    dots[0].cluster_low  = (uint16_t)(new_clus & 0xFFFF);

    uint32_t dir_clus = fs_get_current_dir();
    uint32_t parent_clus = (dir_clus == root_cluster) ? 0 : dir_clus;

    dots[1].attributes = ATTR_DIR;
    dots[1].cluster_high = (uint16_t)(parent_clus >> 16);
    dots[1].cluster_low  = (uint16_t)(parent_clus & 0xFFFF);

    if (!write_cluster(new_clus, dir_buff)) {
        fat_set_entry(new_clus, 0);
        return FS_ERR_IO;
    }

    uint32_t per_clus = cluster_bytes / 32;

    while (dir_clus >= 2 && dir_clus < 0x0FFFFFF8) {
        read_cluster(dir_clus, dir_buff);
        fat_entry_t* entries = (fat_entry_t*)dir_buff;

        for (uint32_t i = 0; i < per_clus; i++) {
            if (entries[i].name[0] == 0x00 || entries[i].name[0] == ENTRY_DELETED) {
                uint8_t* raw = (uint8_t*)&entries[i];
                for (int b = 0; b < 32; b++) raw[b] = 0;

                format_fat_name(name, entries[i].name);
                entries[i].attributes   = ATTR_DIR;
                entries[i].cluster_high = (uint16_t)(new_clus >> 16);
                entries[i].cluster_low  = (uint16_t)(new_clus & 0xFFFF);
                entries[i].file_size    = 0;

                if (!write_cluster(dir_clus, dir_buff)) {
                    fat_set_entry(new_clus, 0);
                    return FS_ERR_IO;
                }
                return FS_OK;
            }
        }
        dir_clus = get_next_cluster(dir_clus);
    }

    fat_set_entry(new_clus, 0);
    return FS_ERR_DIRFULL;
}

void remove_dir(const char* name) {
    if (!fs_is_ready() || !name || name[0] == '\0') return;

    if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
        print("\nCannot remove '.' or '..'\n");
        return;
    }

    uint8_t target[11];
    format_fat_name(name, target);

    uint32_t dir_clus = fs_get_current_dir();
    uint32_t per_clus = fs_cluster_size() / 32;

    while (dir_clus >= 2 && dir_clus < 0x0FFFFFF8) {
        read_cluster(dir_clus, dir_buff);
        fat_entry_t* entries = (fat_entry_t*)dir_buff;

        for (uint32_t i = 0; i < per_clus; i++) {
            if (entries[i].name[0] == 0x00) {
                print("\nDirectory not found\n");
                return;
            }
            if (entries[i].name[0] == ENTRY_DELETED) continue;
            if (entries[i].attributes == ATTR_LONG_NAME) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;
            if (!fat_name_equal(entries[i].name, target)) continue;

            if (!(entries[i].attributes & ATTR_DIR)) {
                print("\nNot a directory\n");
                return;
            }

            uint32_t clus = ((uint32_t)entries[i].cluster_high << 16) | entries[i].cluster_low;

            if (!dir_is_empty(clus)) {
                print("\nDirectory not empty\n");
                return;
            }

            entries[i].name[0] = ENTRY_DELETED;
            write_cluster(dir_clus, dir_buff);

            free_cluster_chain(clus);
            return;
        }
        dir_clus = get_next_cluster(dir_clus);
    }

    print("\nDirectory not found\n");
}
