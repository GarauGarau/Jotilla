/* Punto di ingresso Jotilla: gestisce finestre note, archivio e ciclo GTK. */
#include <gtk/gtk.h>
#include <glib.h>
#include <glib-unix.h>
#include <cairo.h>
#include <signal.h>
#include <errno.h>
#include <string.h>
#include "jotilla.h"
#include "note_window.h"
#include "archive_window.h"
#include "platform.h"

enum { DOUBLE_SPACE_MS = 300 };

typedef struct {
    gint x, y;
    gboolean valid;
} NoteOrigin;

typedef struct {
    Store *store;
    GtkWidget *archive;
    int window_count;
    GPtrArray *note_windows;
    GtkStatusIcon *tray_icon;
    GtkWidget *tray_menu;
    GtkWidget *tray_startup_item;
    guint tray_click_timer;
    guint space_timer;
    gint64 space_time;
    NoteOrigin space_origin;
    int tray_clicks;
    char *last_note;
    gboolean last_note_dirty;
    gboolean restoring;
    gboolean preserving_open;
    GApplication *gapp;
} AppCtx;

typedef struct {
    AppCtx *ctx;
    Note *note;
} NoteRef;

static void open_note(AppCtx *ctx, Note *note);
static void on_new_note(gpointer data);
static void on_show_archive(gpointer data);
static void on_archive_destroy(GtkWidget *widget, gpointer data);

/* Mostra un errore all'utente (equivalente delle MessageBox Windows). */
static void report_ui_error(const char *message)
{
    GtkWidget *dialog = gtk_message_dialog_new(
        NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
        "%s", message != NULL ? message : "Unknown error");

    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

/* Carica l'identita' dell'ultima nota usata da questo archivio. */
static void load_last_note(AppCtx *ctx)
{
    char *id;

    if (ctx == NULL)
        return;
    g_free(ctx->last_note);
    ctx->last_note = NULL;
    ctx->last_note_dirty = FALSE;
    if (ctx->store == NULL)
        return;
    id = store_app_get_string(ctx->store, "last_note");
    if (id != NULL && note_id_supported(id) &&
        strspn(id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") ==
            strlen(id)) {
        ctx->last_note = id;
    } else {
        g_free(id);
    }
}

/* Ricorda la nota attiva senza trattenere puntatori a note liberate. */
static void remember_note(AppCtx *ctx, Note *note)
{
    if (ctx == NULL || note == NULL || note->id == NULL || ctx->restoring)
        return;
    if (g_strcmp0(ctx->last_note, note->id) == 0)
        return;
    g_free(ctx->last_note);
    ctx->last_note = g_strdup(note->id);
    ctx->last_note_dirty = TRUE;
}

/* Persiste l'ultima nota nella sezione [app] dell'archivio. */
static gboolean save_last_note(AppCtx *ctx)
{
    if (ctx == NULL || ctx->store == NULL || !ctx->last_note_dirty)
        return TRUE;
    if (!store_app_set_string(ctx->store, "last_note",
                              ctx->last_note != NULL ? ctx->last_note : ""))
        return FALSE;
    ctx->last_note_dirty = FALSE;
    return TRUE;
}

/* Callback di focus della nota. */
static void on_note_focused(Note *note, gpointer data)
{
    remember_note(data, note);
}

/* Salva tutte le finestre nota aperte (usato alla chiusura). */
static gboolean save_open_notes(AppCtx *ctx)
{
    gboolean ok = TRUE;
    for (guint i = 0; i < ctx->note_windows->len; ++i) {
        GtkWidget *window = g_ptr_array_index(ctx->note_windows, i);
        if (!note_window_flush(window)) ok = FALSE;
    }
    return save_last_note(ctx) && ok;
}

/* A second explicit app launch creates a note. */
static void on_app_activate(GApplication *app, gpointer data)
{
    AppCtx *ctx = data;

    (void)app;
    if (ctx == NULL || ctx->store == NULL)
        return;

    on_new_note(ctx);
}

/* Aggiorna l'archivio quando una nota cambia. */
static void on_note_changed(Note *note, gpointer data)
{
    AppCtx *ctx = data;
    (void)note;
    if (ctx->archive != NULL)
        archive_window_refresh(ctx->archive);
}

/* Crea una nuova nota e la apre. */
static void on_new_note(gpointer data)
{
    AppCtx *ctx = data;
    Note *note = store_new(ctx->store, "");
    if (note != NULL)
        open_note(ctx, note);
}

static NoteOrigin pointer_origin(void)
{
    NoteOrigin origin = {0};
    if (!platform_is_wayland()) {
        GdkDisplay *display = gdk_display_get_default();
        GdkSeat *seat = display ? gdk_display_get_default_seat(display) : NULL;
        GdkDevice *pointer = seat ? gdk_seat_get_pointer(seat) : NULL;

        if (pointer != NULL) {
            gdk_device_get_position(pointer, NULL, &origin.x, &origin.y);
            origin.valid = TRUE;
        }
    }
    return origin;
}

static void create_at(AppCtx *ctx, NoteOrigin origin)
{
    if (!ctx->store) return;
    Note *note = store_new(ctx->store, "");
    if (note == NULL)
        return;
    if (origin.valid) {
        note->x = origin.x;
        note->y = origin.y;
    }
    open_note(ctx, note);
}

static void on_hotkey_new_note(gpointer data)
{
    create_at(data, pointer_origin());
}

/* Chiude una finestra nota prima che l'archivio ne elimini i file. */
static void on_archive_delete(const char *id, gpointer data)
{
    AppCtx *ctx = data;
    guint i;

    if (ctx == NULL || ctx->note_windows == NULL || id == NULL)
        return;
    for (i = 0; i < ctx->note_windows->len; ++i) {
        GtkWidget *window = g_ptr_array_index(ctx->note_windows, i);
        Note *note = window != NULL ? note_window_get_note(window) : NULL;

        if (note != NULL && g_strcmp0(note->id, id) == 0) {
            g_object_set_data(G_OBJECT(window), "deleted", GINT_TO_POINTER(1));
            gtk_widget_destroy(window);
            break;
        }
    }
}

/* Apre una nota selezionata dall'archivio. */
static void on_archive_open(Note *note, gpointer data)
{
    open_note(data, note);
}

/* Keep windows and store alive until transfer, locking and path commit
   have succeeded. Passing NULL is a reload of external changes. */
static void on_archive_change(const char *path, gboolean move, gpointer data)
{
    AppCtx *ctx = data;
    GError *error = NULL;
    gboolean copies_left;
    if (!save_open_notes(ctx)) {
        report_ui_error("Could not save your notes. The archive was not changed.");
        return;
    }
    Store *next = store_switch(ctx->store, path, move, &copies_left, &error);
    if (!next) {
        report_ui_error(error ? error->message : "Could not open the archive.");
        g_clear_error(&error);
        return;
    }
    ctx->preserving_open = TRUE;
    if (ctx->archive) gtk_widget_destroy(ctx->archive);
    while (ctx->note_windows->len)
        gtk_widget_destroy(g_ptr_array_index(ctx->note_windows, ctx->note_windows->len - 1));
    store_free(ctx->store);
    ctx->store = next;
    ctx->preserving_open = FALSE;
    load_last_note(ctx);
    ctx->restoring = TRUE;
    for (guint i = 0; i < next->notes->len; ++i) {
        Note *note = g_ptr_array_index(next->notes, i);
        if (note->open) open_note(ctx, note);
    }
    ctx->restoring = FALSE;
    on_show_archive(ctx);
    if (copies_left)
        report_ui_error("The new archive is active. Some original files remain in the previous folder.");
}

/* Mostra o crea la finestra archivio. */
static void on_show_archive(gpointer data)
{
    AppCtx *ctx = data;
    if (ctx->archive == NULL) {
        ctx->archive = archive_window_new(ctx->store);
        archive_window_set_open_callback(ctx->archive, on_archive_open, ctx);
        archive_window_set_delete_callback(ctx->archive, on_archive_delete, ctx);
        archive_window_set_change_callback(ctx->archive, on_archive_change, ctx);
        g_signal_connect(ctx->archive, "destroy",
                         G_CALLBACK(on_archive_destroy), ctx);
        ctx->window_count++;
    }
    gtk_window_present(GTK_WINDOW(ctx->archive));
}

static void on_search_notes(gpointer data)
{
    AppCtx *ctx = data;
    if (!ctx->store || !save_open_notes(ctx)) {
        report_ui_error("Could not save all notes before searching.");
        return;
    }
    on_show_archive(ctx);
    archive_window_focus_search(ctx->archive);
}

static gboolean finish_space(gpointer data)
{
    AppCtx *ctx = data;
    ctx->space_timer = 0;
    create_at(ctx, ctx->space_origin);
    return G_SOURCE_REMOVE;
}

/* Keyboard grabs and desktop commands share one pending tap per instance. */
static void on_space(gpointer data)
{
    AppCtx *ctx = data;
    gint64 now = g_get_monotonic_time();
    if (ctx->space_timer) {
        g_clear_handle_id(&ctx->space_timer, g_source_remove);
        if (now - ctx->space_time <= DOUBLE_SPACE_MS * 1000) {
            on_search_notes(ctx);
            return;
        }
        create_at(ctx, ctx->space_origin);
    }
    ctx->space_time = now;
    ctx->space_origin = pointer_origin();
    ctx->space_timer = g_timeout_add(DOUBLE_SPACE_MS, finish_space, ctx);
}

static void activate_desktop(GSimpleAction *action, GVariant *parameter, gpointer data)
{
    (void)parameter;
    if (g_str_equal(g_action_get_name(G_ACTION(action)), "shortcut")) on_space(data);
    else on_search_notes(data);
}

/* Richiama l'ultima nota usata; se manca apre l'archivio. */
static void on_recall_note(gpointer data)
{
    AppCtx *ctx = data;
    Note *note = NULL;
    guint i;

    if (ctx == NULL || ctx->store == NULL)
        return;
    if (ctx->last_note != NULL)
        note = store_get(ctx->store, ctx->last_note);
    if (note == NULL) {
        on_show_archive(ctx);
        return;
    }
    open_note(ctx, note);
    for (i = 0; i < ctx->note_windows->len; ++i) {
        GtkWidget *window = g_ptr_array_index(ctx->note_windows, i);
        Note *current = window != NULL ? note_window_get_note(window) : NULL;

        if (current == note) {
            note_window_expand(window);
            gtk_window_present(GTK_WINDOW(window));
            break;
        }
    }
    remember_note(ctx, note);
}

/* Esce dall'app se non restano finestre. */
static gboolean maybe_quit_idle(gpointer data)
{
    AppCtx *ctx = data;

    if (ctx == NULL)
        return G_SOURCE_REMOVE;

    if (ctx->window_count <= 0) {
        /* Come Windows/macOS resta nel tray/menu bar quando e' disponibile. */
        if (ctx->space_timer || (ctx->tray_icon != NULL && gtk_status_icon_is_embedded(ctx->tray_icon)))
            return G_SOURCE_REMOVE;
        gtk_main_quit();
    }
    return G_SOURCE_REMOVE;
}

/* Salva la nota e aggiorna il contatore finestre alla chiusura. */
static void on_note_destroy(GtkWidget *widget, gpointer data)
{
    NoteRef *ref = data;

    if (ref != NULL) {
        if (ref->ctx->note_windows != NULL)
            g_ptr_array_remove(ref->ctx->note_windows, widget);
        if (ref->note != NULL &&
            !GPOINTER_TO_INT(g_object_get_data(G_OBJECT(widget), "deleted")) &&
            !ref->ctx->preserving_open) {
            GError *err = NULL;
            ref->note->open = FALSE;
            if (!store_flush(ref->ctx->store, ref->note, &err)) {
                if (err != NULL) {
                    g_warning("Could not save note: %s", err->message);
                    g_error_free(err);
                }
            }
        }
        {
            AppCtx *ctx = ref->ctx;
            if (ctx->window_count > 0)
                ctx->window_count--;
            g_free(ref);
            g_idle_add(maybe_quit_idle, ctx);
        }
    }
}

/* Resetta l'archivio e aggiorna il contatore finestre. */
static void on_archive_destroy(GtkWidget *widget, gpointer data)
{
    AppCtx *ctx = data;
    (void)widget;
    if (ctx != NULL) {
        ctx->archive = NULL;
        if (ctx->window_count > 0)
            ctx->window_count--;
    }
    g_idle_add(maybe_quit_idle, ctx);
}

/* Apre una nota in nuova finestra, salvandola e collegando callback. */
static void open_note(AppCtx *ctx, Note *note)
{
    GtkWidget *window;
    NoteRef *ref;
    GError *err = NULL;

    if (ctx == NULL || note == NULL)
        return;

    /* Riusa la finestra esistente: due finestre sulla stessa nota
       condividerebbero il Note e diventerebbero use-after-free. */
    if (ctx->note_windows != NULL) {
        guint i;

        for (i = 0; i < ctx->note_windows->len; ++i) {
            GtkWidget *existing = g_ptr_array_index(ctx->note_windows, i);
            Note *current = existing != NULL ? note_window_get_note(existing) : NULL;

            if (current == note ||
                (current != NULL && g_strcmp0(current->id, note->id) == 0)) {
                remember_note(ctx, note);
                gtk_window_present(GTK_WINDOW(existing));
                return;
            }
        }
    }

    gboolean reopen = !note->open;
    note->open = TRUE;
    if (reopen && !store_flush(ctx->store, note, &err)) {
        if (err != NULL) {
            g_warning("Could not save note: %s", err->message);
            g_error_free(err);
        }
    }

    window = note_window_new(ctx->store, note);
    if (window == NULL)
        return;

    note_window_set_changed_callback(window, on_note_changed, ctx);
    note_window_set_focus_callback(window, on_note_focused, ctx);
    note_window_set_new_callback(window, on_new_note, ctx);
    note_window_set_archive_callback(window, on_show_archive, ctx);

    ref = g_new0(NoteRef, 1);
    ref->ctx = ctx;
    ref->note = note;
    g_signal_connect(window, "destroy", G_CALLBACK(on_note_destroy), ref);

    if (ctx->note_windows == NULL)
        ctx->note_windows = g_ptr_array_new();
    g_ptr_array_add(ctx->note_windows, window);

    ctx->window_count++;
    gtk_widget_show_all(window);
    gtk_window_present(GTK_WINDOW(window));
    remember_note(ctx, note);
}

/* Forza l'uscita dal ciclo GTK (smoke test). */
static gboolean quit_loop(gpointer data)
{
    (void)data;
    gtk_main_quit();
    return G_SOURCE_REMOVE;
}

/* ------------------------------- Tray -------------------------------- */

/* Disegna l'icona del tray: quadrato giallo arrotondato con punto scuro. */
static GdkPixbuf *make_tray_pixbuf(void)
{
    const int size = 22;
    cairo_surface_t *surface;
    cairo_t *cr;
    GdkPixbuf *pixbuf;

    surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return NULL;
    }

    cr = cairo_create(surface);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);

    cairo_new_sub_path(cr);
    cairo_arc(cr, 16.0, 6.0, 4.0, -G_PI / 2.0, 0.0);
    cairo_arc(cr, 16.0, 16.0, 4.0, 0.0, G_PI / 2.0);
    cairo_arc(cr, 6.0, 16.0, 4.0, G_PI / 2.0, G_PI);
    cairo_arc(cr, 6.0, 6.0, 4.0, G_PI, 3.0 * G_PI / 2.0);
    cairo_close_path(cr);

    cairo_set_source_rgb(cr, 0.98, 0.85, 0.24);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.16, 0.13, 0.07);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);

    cairo_arc(cr, 11.0, 11.0, 2.6, 0.0, 2.0 * G_PI);
    cairo_set_source_rgb(cr, 0.16, 0.13, 0.07);
    cairo_fill(cr);

    cairo_destroy(cr);
    cairo_surface_flush(surface);
    pixbuf = gdk_pixbuf_get_from_surface(surface, 0, 0, size, size);
    cairo_surface_destroy(surface);
    return pixbuf;
}

/* Timer del click singolo: crea una nota solo se non arriva un doppio. */
static gboolean tray_click_timeout(gpointer data)
{
    AppCtx *ctx = data;

    ctx->tray_click_timer = 0;
    if (ctx->tray_clicks == 1)
        on_recall_note(ctx);
    ctx->tray_clicks = 0;
    return G_SOURCE_REMOVE;
}

/* Click sinistro sul tray: singolo = ultima nota, doppio = archivio. */
static void on_tray_activate(GtkStatusIcon *icon, gpointer data)
{
    AppCtx *ctx = data;

    (void)icon;
    ctx->tray_clicks++;

    if (ctx->tray_clicks >= 2) {
        if (ctx->tray_click_timer != 0) {
            g_source_remove(ctx->tray_click_timer);
            ctx->tray_click_timer = 0;
        }
        ctx->tray_clicks = 0;
        on_show_archive(ctx);
    } else if (ctx->tray_click_timer == 0) {
        ctx->tray_click_timer = g_timeout_add(250, tray_click_timeout, ctx);
    }
}

/* Voce menu "Browse notes". */
static void on_tray_browse(GtkMenuItem *item, gpointer data)
{
    (void)item;
    on_show_archive(data);
}

/* Voce menu "New note". */
static void on_tray_new(GtkMenuItem *item, gpointer data)
{
    (void)item;
    on_new_note(data);
}

/* Voce menu "Exit": salva le note e termina il ciclo. */
static void on_tray_exit(GtkMenuItem *item, gpointer data)
{
    AppCtx *ctx = data;

    (void)item;
    if (!save_open_notes(ctx)) {
        GtkWidget *dialog = gtk_message_dialog_new(
            NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
            "Some notes could not be saved. Check that the archive is writable.");

        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        return;
    }
    gtk_main_quit();
}

/* Voce menu "Start at login". */
static void on_tray_startup_toggled(GtkCheckMenuItem *item, gpointer data)
{
    AppCtx *ctx = data;
    gboolean enabled = gtk_check_menu_item_get_active(item);

    if (ctx->store->portable || !platform_autostart_set(enabled)) {
        g_warning("Could not %s the autostart entry.",
                  enabled ? "create" : "remove");
        g_signal_handlers_block_by_func(item,
                                        G_CALLBACK(on_tray_startup_toggled),
                                        ctx);
        gtk_check_menu_item_set_active(item, !enabled);
        g_signal_handlers_unblock_by_func(item,
                                          G_CALLBACK(on_tray_startup_toggled),
                                          ctx);
    }
}

/* Sincronizza il check "Start at login" con lo stato su disco. */
static void update_tray_startup_item(AppCtx *ctx)
{
    gboolean enabled;

    if (ctx->tray_startup_item == NULL)
        return;

    enabled = !ctx->store->portable && platform_autostart_enabled();
    g_signal_handlers_block_by_func(ctx->tray_startup_item,
                                    G_CALLBACK(on_tray_startup_toggled), ctx);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(ctx->tray_startup_item),
                                   enabled);
    g_signal_handlers_unblock_by_func(ctx->tray_startup_item,
                                      G_CALLBACK(on_tray_startup_toggled), ctx);
}

/* Apre il menu contestuale del tray. */
static void on_tray_popup(GtkStatusIcon *icon, guint button,
                          guint activate_time, gpointer data)
{
    AppCtx *ctx = data;

    if (ctx->tray_menu == NULL)
        return;

    update_tray_startup_item(ctx);
    gtk_widget_show_all(ctx->tray_menu);
    gtk_menu_popup(GTK_MENU(ctx->tray_menu), NULL, NULL,
                   gtk_status_icon_position_menu, icon, button, activate_time);
}

/* Crea icona e menu del tray (solo X11/XWayland). */
static void setup_tray(AppCtx *ctx)
{
#if defined(GDK_WINDOWING_X11)
    GdkPixbuf *pixbuf;
    GtkWidget *item;

    if (platform_is_wayland()) {
        g_warning("System tray is only available on X11/XWayland; "
                  "skipping the tray icon.");
        return;
    }

    ctx->tray_menu = gtk_menu_new();

    item = gtk_menu_item_new_with_label("Browse notes");
    g_signal_connect(item, "activate", G_CALLBACK(on_tray_browse), ctx);
    gtk_menu_shell_append(GTK_MENU_SHELL(ctx->tray_menu), item);
    item = gtk_menu_item_new_with_label("Search notes    Ctrl+Shift+Space, Space");
    g_signal_connect_swapped(item, "activate", G_CALLBACK(on_search_notes), ctx);
    gtk_menu_shell_append(GTK_MENU_SHELL(ctx->tray_menu), item);

    item = gtk_menu_item_new_with_label("New note    Ctrl+Shift+Space");
    g_signal_connect(item, "activate", G_CALLBACK(on_tray_new), ctx);
    gtk_menu_shell_append(GTK_MENU_SHELL(ctx->tray_menu), item);

    gtk_menu_shell_append(GTK_MENU_SHELL(ctx->tray_menu),
                          gtk_separator_menu_item_new());

    ctx->tray_startup_item = gtk_check_menu_item_new_with_label("Start at login");
    gtk_widget_set_sensitive(ctx->tray_startup_item, !ctx->store->portable);
    update_tray_startup_item(ctx);
    g_signal_connect(ctx->tray_startup_item, "toggled",
                     G_CALLBACK(on_tray_startup_toggled), ctx);
    gtk_menu_shell_append(GTK_MENU_SHELL(ctx->tray_menu),
                          ctx->tray_startup_item);

    item = gtk_menu_item_new_with_label("Exit");
    g_signal_connect(item, "activate", G_CALLBACK(on_tray_exit), ctx);
    gtk_menu_shell_append(GTK_MENU_SHELL(ctx->tray_menu), item);

    gtk_widget_show_all(ctx->tray_menu);

    pixbuf = make_tray_pixbuf();
    if (pixbuf == NULL) {
        g_warning("Could not create the tray icon.");
        return;
    }

    ctx->tray_icon = gtk_status_icon_new_from_pixbuf(pixbuf);
    g_object_unref(pixbuf);
    gtk_status_icon_set_tooltip_text(
        ctx->tray_icon,
        "Jotilla - last note, double-click for explorer\nHold Ctrl+Shift and tap Space once for a note, twice to search");
    gtk_status_icon_set_visible(ctx->tray_icon, TRUE);
    g_signal_connect(ctx->tray_icon, "activate",
                     G_CALLBACK(on_tray_activate), ctx);
    g_signal_connect(ctx->tray_icon, "popup-menu",
                     G_CALLBACK(on_tray_popup), ctx);
#else
    (void)ctx;
    g_warning("System tray is not available: GTK built without X11 support.");
#endif
}

/* Salva le note e termina su SIGTERM/SIGINT. */
static gboolean on_terminate_signal(gpointer data)
{
    if (!save_open_notes(data)) {
        report_ui_error("Could not save all notes. Jotilla will stay open.");
        return G_SOURCE_CONTINUE;
    }
    gtk_main_quit();
    return G_SOURCE_REMOVE;
}

/* Rilascia risorse GUI prima di liberare lo store. */
static void teardown(AppCtx *ctx, GApplication *gapp)
{
    platform_hotkey_uninstall();
    g_clear_handle_id(&ctx->space_timer, g_source_remove);

    if (ctx->tray_icon != NULL) {
        gtk_status_icon_set_visible(ctx->tray_icon, FALSE);
        g_object_unref(ctx->tray_icon);
        ctx->tray_icon = NULL;
    }

    if (ctx->tray_menu != NULL) {
        gtk_widget_destroy(ctx->tray_menu);
        ctx->tray_menu = NULL;
    }

    ctx->preserving_open = TRUE;
    if (ctx->note_windows != NULL) {
        while (ctx->note_windows->len > 0) {
            GtkWidget *window = g_ptr_array_index(ctx->note_windows,
                                                  ctx->note_windows->len - 1);
            gtk_widget_destroy(window);
        }
        g_ptr_array_free(ctx->note_windows, TRUE);
        ctx->note_windows = NULL;
    }

    if (ctx->archive != NULL)
        gtk_widget_destroy(ctx->archive);

    (void)save_last_note(ctx);

    if (gapp != NULL)
        g_object_unref(gapp);
}

/* Esegue test interni su store e ricerca, poi pulisce. */
static int run_self_test(const char *archive_dir, const char *config_dir)
{
    char *tmp = g_dir_make_tmp("jotilla-selftest-XXXXXX", NULL);
    char *notes = archive_dir != NULL ? g_strdup(archive_dir) : g_build_filename(tmp, "notes", NULL);
    char *cfg = config_dir != NULL ? g_strdup(config_dir) : g_build_filename(tmp, "cfg", NULL);
    GError *err = NULL;
    Store *store;
    Note *note;
    GPtrArray *hits;
    int rc = 0;

    if (tmp == NULL) {
        g_printerr("self-test: cannot create temp dir\n");
        return 1;
    }

    store = store_open(notes, cfg, &err);
    if (store == NULL) {
        g_printerr("self-test: store_open failed: %s\n", err != NULL ? err->message : "unknown");
        g_clear_error(&err);
        rc = 1;
        goto out;
    }

    note = store_new(store, "hello self test");
    if (note == NULL) {
        g_printerr("self-test: store_new failed\n");
        rc = 1;
        goto out_store;
    }

    store_set_tags(store, note, "Work; urgent");
    store_set_date(store, note, 20260101);

    hits = store_search(store, "hello", NULL, &err);
    if (hits == NULL || hits->len != 1) {
        g_printerr("self-test: search failed\n");
        rc = 1;
    }
    if (hits != NULL)
        g_ptr_array_free(hits, TRUE);

    hits = store_search(store, "", "urgent", &err);
    if (hits == NULL || hits->len != 1) {
        g_printerr("self-test: tag search failed\n");
        rc = 1;
    }
    if (hits != NULL)
        g_ptr_array_free(hits, TRUE);

    if (store_get(store, note->id) == NULL) {
        g_printerr("self-test: lookup failed\n");
        rc = 1;
    }

    if (rc == 0)
        g_print("SELF-TEST OK\n");

out_store:
    store_free(store);
out:
    if (tmp != NULL) {
        const char *args[] = { "rm", "-rf", "--", tmp, NULL };
        g_spawn_sync(NULL, (char **)args, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL,
                     NULL, NULL, NULL, NULL);
    }
    g_free(tmp);
    g_free(notes);
    g_free(cfg);
    return rc;
}

/* Inizializza GTK, apre store e note, avvia il ciclo principale. */
int main(int argc, char **argv)
{
    char *archive_dir = NULL;
    char *config_dir = NULL;
    gboolean self_test = FALSE;
    gboolean smoke_test = FALSE, search = FALSE, startup = FALSE, create = FALSE;
    gboolean shortcut = FALSE;
    GError *err = NULL;
    GOptionEntry entries[] = {
        {"shortcut", 0, 0, G_OPTION_ARG_NONE, &shortcut, "Tap once to create a note or twice to search", NULL},
        {"search", 0, 0, G_OPTION_ARG_NONE, &search, "Search all notes", NULL},
        {"new", 0, 0, G_OPTION_ARG_NONE, &create, "Create a note at the pointer", NULL},
        {"startup", 0, 0, G_OPTION_ARG_NONE, &startup, "Restore the session at sign-in", NULL},
        {"archive", 'a', 0, G_OPTION_ARG_FILENAME, &archive_dir, "Archive directory", "DIR"},
        {"config", 'c', 0, G_OPTION_ARG_FILENAME, &config_dir, "Config directory", "DIR"},
        {"self-test", 0, 0, G_OPTION_ARG_NONE, &self_test, "Run internal self test and exit", NULL},
        {"smoke-test", 0, 0, G_OPTION_ARG_NONE, &smoke_test, "Open windows, run briefly, exit", NULL},
        {NULL}
    };
    GOptionContext *opt = g_option_context_new(NULL);
    AppCtx ctx = {0};
    GApplication *gapp = NULL;

    g_option_context_add_main_entries(opt, entries, NULL);
    g_option_context_add_group(opt, gtk_get_option_group(TRUE));

    if (!g_option_context_parse(opt, &argc, &argv, &err)) {
        g_printerr("option parsing failed: %s\n", err != NULL ? err->message : "unknown");
        g_clear_error(&err);
        g_option_context_free(opt);
        return 2;
    }
    g_option_context_free(opt);

    if (self_test) {
        int rc = run_self_test(archive_dir, config_dir);
        g_free(archive_dir);
        g_free(config_dir);
        return rc;
    }

    /* Istanza unica tramite GApplication (D-Bus). */
    {
        char *app_id;
        if (g_getenv("JOTILLA_NO_SINGLE_INSTANCE") != NULL)
            app_id = g_strdup_printf("org.jotilla.Jotilla.test%d", (int)getpid());
        else
            app_id = g_strdup("org.jotilla.Jotilla");
        gapp = g_application_new(app_id, G_APPLICATION_DEFAULT_FLAGS);
        g_free(app_id);
    }
    g_signal_connect(gapp, "activate", G_CALLBACK(on_app_activate), &ctx);
    static const GActionEntry actions[] = {
        { .name = "search", .activate = activate_desktop },
        { .name = "shortcut", .activate = activate_desktop }
    };
    g_action_map_add_action_entries(G_ACTION_MAP(gapp), actions, G_N_ELEMENTS(actions), &ctx);

    if (!g_application_register(gapp, NULL, &err)) {
        g_printerr("Cannot register Jotilla: %s\n", err->message);
        g_clear_error(&err);
        g_object_unref(gapp);
        g_free(archive_dir);
        g_free(config_dir);
        return 1;
    }

    if (g_application_get_is_remote(gapp)) {
        if (search) g_action_group_activate_action(G_ACTION_GROUP(gapp), "search", NULL);
        else if (shortcut) g_action_group_activate_action(G_ACTION_GROUP(gapp), "shortcut", NULL);
        else if (!startup) g_application_activate(gapp);
        GDBusConnection *bus = g_application_get_dbus_connection(gapp);
        if (bus) g_dbus_connection_flush_sync(bus, NULL, NULL);
        g_object_unref(gapp);
        g_free(archive_dir);
        g_free(config_dir);
        return 0;
    }

    ctx.gapp = gapp;

    ctx.store = store_open(archive_dir, config_dir, &err);
    if (ctx.store == NULL) {
        char *message = g_strdup_printf(
            "The notes archive could not be opened: %s",
            err != NULL ? err->message : "unknown error");

        report_ui_error(message);
        g_free(message);
        g_clear_error(&err);
        g_object_unref(gapp);
        g_free(archive_dir);
        g_free(config_dir);
        return 1;
    }
    ctx.note_windows = g_ptr_array_new();
    load_last_note(&ctx);
    ctx.restoring = TRUE;

    for (guint i = 0; i < ctx.store->notes->len; ++i) {
        Note *note = g_ptr_array_index(ctx.store->notes, i);
        if (note->open) open_note(&ctx, note);
    }
    ctx.restoring = FALSE;
    if (search) on_search_notes(&ctx);
    else if (shortcut) on_space(&ctx);
    else if (create) on_hotkey_new_note(&ctx);
    else if (!startup && !ctx.note_windows->len) {
        if (ctx.store->notes->len) on_recall_note(&ctx);
        else open_note(&ctx, store_new(ctx.store, smoke_test ? "smoke test" : ""));
    }
    if (ctx.last_note == NULL && ctx.store->notes->len > 0)
        remember_note(&ctx, g_ptr_array_index(ctx.store->notes, 0));

    g_unix_signal_add(SIGTERM, on_terminate_signal, &ctx);
    g_unix_signal_add(SIGINT, on_terminate_signal, &ctx);

    setup_tray(&ctx);
    platform_hotkey_install(on_space, on_hotkey_new_note, &ctx);

    if (smoke_test) {
        on_show_archive(&ctx);
        g_timeout_add(1200, quit_loop, NULL);
    }

    gtk_main();

    teardown(&ctx, gapp);
    store_free(ctx.store);
    g_free(ctx.last_note);
    g_free(archive_dir);
    g_free(config_dir);
    return 0;
}
