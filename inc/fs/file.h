#ifndef FILE_H
#define FILE_H

#include "lib/stdint.h"
#include "lib/stddef.h"
#include "fs/fs.h"

int fs_find_file(const char* filename, file_info_t* out);
int fs_find_file_in_cluster(uint32_t cluster, const char* filename, file_info_t* out);
uint32_t fs_read_file(const file_info_t* info, uint8_t* dest, uint32_t max_size);
int32_t sys_read_file(const char* name, char* buffer, uint32_t size);
int fs_create_file(const char* name);
int fs_write_file(const char* name, const char* data, uint32_t size);
int fs_append_file(const char* name, const char* data, uint32_t size);
int remove_file(const char* name);
int rename_file(const char* old_name, const char* new_name);
int move_file(const char* src_path, const char* dst_path);
int copy_file(const char* src_path, const char* dst_path);
int get_file_size(const char* filename, size_t* size);

#endif
