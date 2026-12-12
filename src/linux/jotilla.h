/* Native note and archive storage. */

#ifndef JOTILLA_H
#define JOTILLA_H

#include <glib.h>

typedef struct {
    char *id;
    char *text;       /* corpo della nota (senza il prefisso #titolo) */
    char *title;      /* titolo promosso (NULL se nessuno) */
    char *rtf;
    char *tags;
    guint32 date;
    guint32 created, edited;
    gboolean persisted, text_dirty, rich_dirty;
    gint64 written_sec, written_nsec;
    int x, y, w, h;
    int palette;
    int color;
    int size;
    int opacity;
    gboolean open;
    gboolean collapsed;
    gboolean has_title; /* TRUE se il titolo e' stato promosso */
    gboolean custom_ink; /* TRUE se il colore testo e' stato scelto dall'utente */
    gboolean scrolling; /* TRUE se il testo puo' superare l'area visibile */
} Note;

typedef struct {
    char *archive_dir;
    char *config_dir;
    char *notes_ini;
    char *archive_path_file;
    int lock_fd;
    gboolean portable;
    int session_palette;
    GPtrArray *notes;
    struct Ini *metadata;
} Store;

Store *store_open(const char *archive_dir, const char *config_dir, GError **err);
Store *store_switch(Store *current, const char *path, gboolean move,
                    gboolean *copies_left, GError **err);
void store_free(Store *store);
Note *store_new(Store *store, const char *text);
Note *store_get(Store *store, const char *id);
gboolean store_save(Store *store, Note *note, GError **err);
gboolean store_flush(Store *store, Note *note, GError **err);
void store_load_rich(Store *store, Note *note);
gboolean store_delete(Store *store, const char *id, GError **err);
GPtrArray *store_search(Store *store, const char *query, const char *tag, GError **err);
char *store_tags_catalog(Store *store);
char *store_tag_counts(Store *store);
int store_app_get_int(Store *store, const char *key, int fallback);
void store_app_set_int(Store *store, const char *key, int value);
char *store_app_get_string(Store *store, const char *key);
gboolean store_app_set_string(Store *store, const char *key, const char *value);
gboolean note_id_supported(const char *id);
gboolean store_set_archive_path(Store *store, const char *path);
gboolean store_set_tags(Store *store, Note *note, const char *raw);
void store_set_date(Store *store, Note *note, guint32 date);
const char *store_archive_dir(Store *store);
char *store_default_archive_dir(void);
char *store_default_config_dir(void);

#endif
