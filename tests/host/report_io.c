/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <rt_fatfs.h>
#include <stdio.h>
#include <stdlib.h>

/* Stream a single report to the independent host checker. */
static uint32_t size;
static int closed;
uint8_t ffs_stat(FILINFO *info, const char *path)
{
    (void)path;
    info->fsize = size;
    info->fattrib = 0;
    return closed ? FR_OK : FR_NO_FILE;
}

uint8_t ffs_fopen(FIL *f, const char *path, uint8_t mode)
{
    (void)f;
    (void)path;
    if (mode != (FA_CREATE_NEW | FA_WRITE) || closed) abort();
    return FR_OK;
}

uint8_t rt_ffs_write(FIL *file, const char *s, size_t n, size_t *actual)
{
    (void)file;
    *actual = fwrite(s, 1, n, stdout);
    size += *actual;
    return FR_OK;
}

uint8_t ffs_fclose(FIL *f)
{
    (void)f;
    if (closed++) abort();
    return FR_OK;
}
