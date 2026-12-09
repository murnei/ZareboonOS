#ifndef FS_SHELL_H
#define FS_SHELL_H

#include "lib/stdint.h"

int fat32_list_cluster(uint32_t cluster);
int fat32_list_files(const char* path);
int fs_cat(const char* name);

#endif
