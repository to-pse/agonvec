/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_STORE_MOS_H
#define AGONVEC_TEST_STORE_MOS_H

#include <stddef.h>
#include <stdint.h>

enum { FR_OK = 0, FR_DISK_ERR = 1, FR_NO_FILE = 4, FR_NO_PATH = 5, FR_EXIST = 8 };
enum { FA_READ = 1, FA_WRITE = 2, FA_CREATE_ALWAYS = 8 };
typedef struct {
    size_t pos;
    unsigned id;
    uint8_t mode;
} FIL;

uint8_t ffs_fopen(FIL *, const char *, uint8_t);
uint8_t ffs_fclose(FIL *);
size_t ffs_fread(FIL *, char *, size_t);
size_t ffs_fwrite(FIL *, const char *, size_t);
uint8_t ffs_feof(FIL *);
uint8_t ffs_ferror(FIL *);
uint8_t ffs_unlink(const char *);
uint8_t ffs_rename(const char *, const char *);

#endif
