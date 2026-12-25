/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCORESTORE_H
#define AGONVEC_SCORESTORE_H

#include <agonvec/scorecodec.h>

/* Three distinct files on one volume. All storage belongs to the caller.
 * AV_SCORECODEC_BUFFER_SIZE(table.capacity) always suffices. */
typedef struct {
    const char *game, *primary, *backup, *temporary;
    char *buffer;
    size_t size;
} av_scorestore;

typedef uint8_t av_scorestore_result;
enum {
    AV_SCORESTORE_OK,             /* Save installed the verified file. */
    AV_SCORESTORE_PRIMARY, AV_SCORESTORE_BACKUP, AV_SCORESTORE_TEMPORARY,
    AV_SCORESTORE_MISSING, AV_SCORESTORE_INVALID, AV_SCORESTORE_IO_ERROR,
    AV_SCORESTORE_BAD_ARGUMENT, AV_SCORESTORE_NO_SPACE, AV_SCORESTORE_INVALID_TABLE,
    AV_SCORESTORE_CONFLICT, AV_SCORESTORE_PROTECT_FAILED, AV_SCORESTORE_WRITE_FAILED,
    AV_SCORESTORE_VERIFY_FAILED, AV_SCORESTORE_ROTATE_FAILED, AV_SCORESTORE_INSTALL_FAILED,
    AV_SCORESTORE_RESTORED,       /* Save failed; previous primary restored. */
    AV_SCORESTORE_RESTORE_FAILED
};

/* Success returns PRIMARY, BACKUP or TEMPORARY. Format is optional.
 * No file changes. Failure preserves the table and format. */
av_scorestore_result av_scorestore_load(const av_scorestore *store, av_scores *table,
                                        av_score_format *format);

/* Same load. If supplied, had_io_error is cleared before validation and
 * set on any read-side I/O error, even if a later copy loads successfully. */
av_scorestore_result av_scorestore_load_ex(const av_scorestore *store, av_scores *table,
                                           av_score_format *format, bool *had_io_error);

/* Only OK means saved. The table is never modified, even during recovery. */
av_scorestore_result av_scorestore_save(const av_scorestore *store, const av_scores *table);

#endif
