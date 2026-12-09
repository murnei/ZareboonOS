#ifndef DIRECTORY_H
#define DIRECTORY_H

#include "lib/stdint.h"
#include "lib/stddef.h"
#include "fs/fs.h"

#define DIR_OK           0
#define DIR_NOT_FOUND    1
#define DIR_NOT_DIR      2
#define DIR_INVALID_PATH 3
#define DIR_IO_ERR       4

uint32_t fs_get_current_dir(void);
void fs_set_current_dir(uint32_t cluster);

void canonicalize_path(const char* base, const char* input, char* out, size_t max_len);
void fs_split_path(const char* full_path, char* dir_out, char* file_out);
int fs_resolve_path_to_cluster(const char* path, uint32_t* out_cluster);
int resolve_directory(const char* path);

int fs_find_dir(const char* filename, file_info_t* out);
int fs_find_dir_in_cluster(uint32_t cluster, const char* filename, file_info_t* out);
int make_dir(const char* name);
void remove_dir(const char* name);

#endif
