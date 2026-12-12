/* Astrazione piattaforma (Wayland/X11) per Jotilla. */
#include "platform.h"
#include <glib/gstdio.h>
#if defined(GDK_WINDOWING_WAYLAND)
#include <gdk/gdkwayland.h>
#endif
#if defined(GDK_WINDOWING_X11)
#include <gdk/gdkx.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#endif

/* Indica se il display corrente e' Wayland. */
gboolean platform_is_wayland(void)
{
    GdkDisplay *display = gdk_display_get_default();

    if (display == NULL)
        return FALSE;

#if defined(GDK_WINDOWING_WAYLAND)
    return GDK_IS_WAYLAND_DISPLAY(display) ? TRUE : FALSE;
#else
    return FALSE;
#endif
}

/* Restituisce il nome del backend display ("wayland"/"x11"/"unknown"). */
const char *platform_name(void)
{
    GdkDisplay *display = gdk_display_get_default();

    if (display == NULL)
        return "unknown";

#if defined(GDK_WINDOWING_WAYLAND)
    if (GDK_IS_WAYLAND_DISPLAY(display))
        return "wayland";
#endif

#if defined(GDK_WINDOWING_X11)
    if (GDK_IS_X11_DISPLAY(display))
        return "x11";
#endif

    return "unknown";
}

/* Imposta always-on-top, avvisando su Wayland (supporto non garantito). */
void platform_set_keep_above(GtkWidget *window, gboolean above)
{
    if (window == NULL)
        return;

    if (platform_is_wayland())
        g_warning("always-on-top is not guaranteed on Wayland: the compositor "
                  "may ignore it. Run with GDK_BACKEND=x11 for reliable "
                  "keep-above behaviour.");

    gtk_window_set_keep_above(GTK_WINDOW(window), above);
}

/* Imposta finestra appiccicosa (solo X11). */
void platform_set_sticky(GtkWidget *window, gboolean sticky)
{
    if (window == NULL)
        return;

    if (platform_is_wayland()) {
        g_warning("sticky windows are only supported on X11. Run with "
                  "GDK_BACKEND=x11 for sticky behaviour.");
        return;
    }

    if (sticky)
        gtk_window_stick(GTK_WINDOW(window));
    else
        gtk_window_unstick(GTK_WINDOW(window));
}

/* Keep AltGr combinations free. Scope failed grabs to this display. */
#if defined(GDK_WINDOWING_X11)
static struct {
    KeySym symbol;
    unsigned modifiers;
    KeyCode code;
    gboolean down;
    PlatformHotkeyFunc activate;
} shortcuts[] = {
    { XK_space, ControlMask | ShiftMask, 0, FALSE, NULL },
    { XK_KP_Add, ControlMask | Mod1Mask, 0, FALSE, NULL }
};

static const unsigned locks[] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
static gpointer hotkey_data;

static GdkFilterReturn hotkey_filter(GdkXEvent *raw, GdkEvent *event, gpointer data)
{
    XEvent *xev = (XEvent *)raw;
    (void)event;
    if (xev->type != KeyPress && xev->type != KeyRelease) return GDK_FILTER_CONTINUE;
    unsigned state = xev->xkey.state & ~(LockMask | Mod2Mask);
    for (guint i = 0; i < G_N_ELEMENTS(shortcuts); ++i) {
        if (xev->xkey.keycode != shortcuts[i].code) continue;
        if (xev->type == KeyRelease) {
            if (!shortcuts[i].down) return GDK_FILTER_CONTINUE;
            shortcuts[i].down = FALSE;
            return GDK_FILTER_REMOVE;
        }
        if (state == shortcuts[i].modifiers) {
            if (!shortcuts[i].down) {
                shortcuts[i].down = TRUE;
                shortcuts[i].activate(data);
            }
            return GDK_FILTER_REMOVE;
        }
    }
    return GDK_FILTER_CONTINUE;
}
#endif

void platform_hotkey_install(PlatformHotkeyFunc space, PlatformHotkeyFunc keypad, gpointer data)
{
#if defined(GDK_WINDOWING_X11)
    GdkDisplay *display = gdk_display_get_default();
    if (!GDK_IS_X11_DISPLAY(display)) return;
    Display *x = GDK_DISPLAY_XDISPLAY(display);
    /* With detectable repeat, only a physical key-up ends a tap. */
    XkbSetDetectableAutoRepeat(x, True, NULL);
    for (guint i = 0; i < G_N_ELEMENTS(shortcuts); ++i) {
        KeyCode code = XKeysymToKeycode(x, shortcuts[i].symbol);
        if (!code) continue;
        shortcuts[i].code = code;
        shortcuts[i].activate = shortcuts[i].symbol == XK_space ? space : keypad;
        gdk_x11_display_error_trap_push(display);
        for (guint j = 0; j < G_N_ELEMENTS(locks); ++j)
            XGrabKey(x, code, shortcuts[i].modifiers | locks[j], DefaultRootWindow(x),
                     False, GrabModeAsync, GrabModeAsync);
        if (gdk_x11_display_error_trap_pop(display))
            g_warning("Shortcut unavailable for %s", XKeysymToString(shortcuts[i].symbol));
    }
    hotkey_data = data;
    gdk_window_add_filter(NULL, hotkey_filter, data);
#endif
}

void platform_hotkey_uninstall(void)
{
#if defined(GDK_WINDOWING_X11)
    if (!hotkey_data) return;
    gdk_window_remove_filter(NULL, hotkey_filter, hotkey_data);
    hotkey_data = NULL;
    Display *x = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
    for (guint i = 0; i < G_N_ELEMENTS(shortcuts); ++i) {
        if (!shortcuts[i].code) continue;
        for (guint j = 0; j < G_N_ELEMENTS(locks); ++j)
            XUngrabKey(x, shortcuts[i].code, shortcuts[i].modifiers | locks[j],
                       DefaultRootWindow(x));
        shortcuts[i].code = 0;
        shortcuts[i].down = FALSE;
    }
#endif
}

/* ----------------------------- Autostart ------------------------------ */

/* Percorso del file .desktop di autostart dell'utente. */
static char *platform_autostart_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "autostart",
                            "org.jotilla.Jotilla.desktop", NULL);
}

/* True se la voce autostart esiste. */
gboolean platform_autostart_enabled(void)
{
    char *path;
    gboolean exists;

    path = platform_autostart_path();
    exists = g_file_test(path, G_FILE_TEST_IS_REGULAR);
    g_free(path);
    return exists;
}

/* Crea o rimuove la voce autostart puntando all'eseguibile corrente. */
gboolean platform_autostart_set(gboolean enabled)
{
    char *path = platform_autostart_path();
    gboolean ok = FALSE;

    if (!enabled) {
        ok = !g_file_test(path, G_FILE_TEST_EXISTS) || (g_remove(path) == 0);
        g_free(path);
        return ok;
    }

    {
        char *dir = g_path_get_dirname(path);
        char *exe = g_file_read_link("/proc/self/exe", NULL);

        if (exe != NULL && g_mkdir_with_parents(dir, 0700) == 0) {
            GString *quoted = g_string_new("\"");
            const char *p;

            for (p = exe; *p != '\0'; ++p) {
                if (*p == '\\' || *p == '"')
                    g_string_append_c(quoted, '\\');
                g_string_append_c(quoted, *p);
            }
            g_string_append_c(quoted, '"');

            {
                char *contents = g_strdup_printf(
                    "[Desktop Entry]\n"
                    "Type=Application\n"
                    "Name=Jotilla\n"
                    "Comment=Sticky notes\n"
                    "Exec=%s --startup\n"
                    "Terminal=false\n"
                    "X-GNOME-Autostart-enabled=true\n",
                    quoted->str);
                ok = g_file_set_contents(path, contents, -1, NULL);
                g_free(contents);
            }
            g_string_free(quoted, TRUE);
        }
        g_free(exe);
        g_free(dir);
    }

    g_free(path);
    return ok;
}
