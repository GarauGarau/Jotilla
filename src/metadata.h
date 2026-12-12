#ifndef JOTILLA_METADATA_H
#define JOTILLA_METADATA_H
#include <windows.h>

/* Length excludes the extension for directory entries. */
BOOL metadata_note_id(const wchar_t *id, size_t length);

/* One bounded read per snapshot. The caller owns the decoded buffer. */
BOOL metadata_read(const wchar_t *path, wchar_t **result, BOOL *unicode);
typedef struct MetadataCursor { wchar_t *next, *section; } MetadataCursor;
/* Iteration splits the owned buffer in place; returned strings borrow it. */
BOOL metadata_next(MetadataCursor *cursor, wchar_t **key, wchar_t **value);
#endif
