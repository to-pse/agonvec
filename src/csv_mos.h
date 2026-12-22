/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_CSV_MOS_H
#define AGONVEC_CSV_MOS_H

#include <rt_fatfs.h>

/* Private adapter. The host fixture supplies the same four operations. */
typedef FIL csv_file;
enum { CSV_OK = FR_OK, CSV_MISSING = FR_NO_FILE, CSV_EXISTS = FR_EXIST };

/* A null expected size means an occupancy probe, regardless of type. */
static uint8_t csv_stat(const char *path, const uint32_t *expected, bool *matches)
{
    FILINFO info;
    uint8_t rc = ffs_stat(&info, path);
    if (expected && rc == FR_OK)
        *matches = !(info.fattrib & AM_DIR) && info.fsize == *expected;
    return rc;
}

static uint8_t csv_create(csv_file *file, const char *path)
{
    return ffs_fopen(file, path, FA_WRITE | FA_CREATE_NEW);
}

static uint8_t csv_write(csv_file *file, const char *data, size_t bytes, size_t *actual)
{
    return rt_ffs_write(file, data, bytes, actual);
}

static uint8_t csv_close(csv_file *file)
{
    return ffs_fclose(file);
}

#endif
