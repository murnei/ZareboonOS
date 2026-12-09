#include "video/console.h"
#include "video/video.h"
#include "fs/fs_shell.h"
#include "fs/fs.h"
#include "fs/file.h"
#include "fs/directory.h"

static uint8_t shell_buf[16384];

int fat32_list_cluster(uint32_t cluster) {
    if (!fs_is_ready()) {
        return FS_NOT_READY;
    }
    if (cluster == 0) cluster = root_cluster;

    uint32_t current_cluster = cluster;
    uint32_t color = rgb(255, 255, 255);

    while (current_cluster >= 2 && current_cluster < 0x0FFFFFF8) {
        read_cluster(current_cluster, shell_buf);
        fat_entry_t* entries = (fat_entry_t*)shell_buf;

        uint32_t entries_per_cluster = fs_cluster_size() / 32;
        if (entries_per_cluster == 0) break;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if (entries[i].name[0] == 0x00) return FS_OK;
            if (entries[i].name[0] == ENTRY_DELETED) continue;
            if (entries[i].attributes == ATTR_LONG_NAME) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;
            if (entries[i].attributes & ATTR_DIR) color = rgb(0, 0, 255);

            for (uint8_t c = 0; c < 8; c++) {
                if (entries[i].name[c] != ' ') print_char(entries[i].name[c], color);
            }
            if (entries[i].name[8] != ' ' || entries[i].name[9] != ' ' || entries[i].name[10] != ' ') {
                print_char('.', color);
                for (uint8_t c = 8; c < 11; c++) {
                    if (entries[i].name[c] != ' ') print_char(entries[i].name[c], color);
                }
            }
            if (entries[i].attributes & ATTR_DIR) print_char('/', color);
            color = rgb(255, 255, 255);
            print_char('\n', color);
        }

        current_cluster = get_next_cluster(current_cluster);
    }

    return FS_OK;
}

int fat32_list_files(const char* path) {
    uint32_t cluster;
    int err = fs_resolve_path_to_cluster(path, &cluster);
    if (err != FS_OK) {
        return err;
    }
    return fat32_list_cluster(cluster);
}

int fs_cat(const char* name) {
    file_info_t info;
    int r = fs_find_file(name, &info);
    if (r != FS_OK) return r;

    uint32_t cluster = info.start_cluster;
    uint32_t left = info.file_size;
    uint32_t cb = fs_cluster_size();

    while (cluster >= 2 && cluster < 0x0FFFFFF8 && left > 0) {
        read_cluster(cluster, shell_buf);

        uint32_t n = (left < cb) ? left : cb;
        for (uint32_t i = 0; i < n; i++) {
            print_char(shell_buf[i], rgb(255, 255, 255));
        }

        left -= n;
        cluster = get_next_cluster(cluster);
    }

    return FS_OK;
}
