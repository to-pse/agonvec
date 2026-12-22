/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_CSV_RT_FATFS_H
#define AGONVEC_TEST_CSV_RT_FATFS_H

#include <stddef.h>
#include <stdint.h>

enum { FR_OK = 0, FR_DISK_ERR = 1, FR_NO_FILE = 4, FR_NO_PATH = 5, FR_EXIST = 8 };
enum { FA_WRITE = 2, FA_CREATE_NEW = 4, AM_DIR = 16 };
typedef struct { unsigned id; } FIL;
typedef struct { uint32_t fsize; uint8_t fattrib; } FILINFO;

uint8_t ffs_stat(FILINFO *, const char *);
uint8_t ffs_fopen(FIL *, const char *, uint8_t);
uint8_t rt_ffs_write(FIL *, const char *, size_t, size_t *);
uint8_t ffs_fclose(FIL *);

#endif
