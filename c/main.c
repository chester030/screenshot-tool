#include <gtk/gtk.h>
#include <string.h>
#include "app.h"
#include "tab_maak.h"
#include "tab_galerij.h"
#include "utils.h"

/* ── Hulp: maak subprocess launcher met Wayland env ─────── */
static GSubprocessLauncher *maak_launcher(int flags) {
    GSubprocessLauncher *l = g_subprocess_launcher_new(flags);
    const char *wl = g_getenv("WAYLAND_DISPLAY");
    const char *rt = g_getenv("XDG_RUNTIME_DIR");
    g_subprocess_launcher_setenv(l, "WAYLAND_DISPLAY", wl ? wl : "wayland-0", TRUE);
    if (rt) g_subprocess_launcher_setenv(l, "XDG_RUNTIME_DIR", rt, TRUE);
    return l;
}

/* ── Na het opslaan: preview + status + galerij ─────────── */
void na_opslaan(AppState *app, const char *pad) {
    /* Preview */
    GFile *f = g_file_new_for_path(pad);
    gtk_picture_set_file(app->preview_picture, f);
    g_object_unref(f);

    /* Status */
    char *naam = g_path_get_basename(pad);
    char *markup = g_strdup_printf("<span color='green'>Opgeslagen: %s</span>", naam);
    gtk_label_set_markup(app->status_label, markup);
    g_free(markup);
    g_free(naam);

    /* Galerij vernieuwen en ernaar switchen */
    herlaad_galerij(app);
    gtk_notebook_set_current_page(app->notebook, 1);
}

/* ═══════════════════════════════════════════════════════════
   CAPTURE: VOLLEDIG SCHERM
   ═══════════════════════════════════════════════════════════ */
typedef struct { AppState *app; char *pad; } CaptureData;

static void on_grim_klaar(GObject *src, GAsyncResult *res, gpointer user_data) {
    CaptureData *d   = user_data;
    GError      *err = NULL;
    g_subprocess_wait_finish(G_SUBPROCESS(src), res, &err);

    int code = g_subprocess_get_exit_status(G_SUBPROCESS(src));
    if (err || code != 0) {
        gtk_label_set_markup(d->app->status_label,
            "<span color='red'>Fout bij maken screenshot</span>");
        if (err) g_error_free(err);
    } else {
        na_opslaan(d->app, d->pad);
    }

    gtk_window_present(d->app->window);
    g_object_unref(src);
    g_free(d->pad);
    g_free(d);
}

static gboolean start_volledig(gpointer user_data) {
    CaptureData         *d       = user_data;
    GSubprocessLauncher *launcher = maak_launcher(G_SUBPROCESS_FLAGS_NONE);
    GError              *err     = NULL;
    GSubprocess         *proc    = g_subprocess_launcher_spawn(
        launcher, &err, "grim", d->pad, NULL);
    g_object_unref(launcher);
    if (!proc) {
        toon_fout(d->app->window, err ? err->message : "grim mislukt");
        if (err) g_error_free(err);
        gtk_window_present(d->app->window);
        g_free(d->pad);
        g_free(d);
        return G_SOURCE_REMOVE;
    }
    g_subprocess_wait_async(proc, NULL, on_grim_klaar, d);
    return G_SOURCE_REMOVE;
}

/* ═══════════════════════════════════════════════════════════
   CAPTURE: REGIO (slurp → grim)
   ═══════════════════════════════════════════════════════════ */
static void on_grim_regio_klaar(GObject *src, GAsyncResult *res, gpointer user_data) {
    CaptureData *d   = user_data;
    GError      *err = NULL;
    g_subprocess_wait_finish(G_SUBPROCESS(src), res, &err);
    int code = g_subprocess_get_exit_status(G_SUBPROCESS(src));
    if (!err && code == 0)
        na_opslaan(d->app, d->pad);
    else if (err)
        g_error_free(err);

    gtk_window_present(d->app->window);
    g_object_unref(src);
    g_free(d->pad);
    g_free(d);
}

static void on_slurp_klaar(GObject *src, GAsyncResult *res, gpointer user_data) {
    CaptureData *d       = user_data;
    GBytes      *out_b   = NULL;
    GError      *err     = NULL;

    g_subprocess_communicate_finish(G_SUBPROCESS(src), res, &out_b, NULL, &err);
    int code = g_subprocess_get_exit_status(G_SUBPROCESS(src));
    g_object_unref(src);

    if (err || code != 0 || !out_b) {
        /* Gebruiker heeft geannuleerd */
        gtk_window_present(d->app->window);
        if (err) g_error_free(err);
        if (out_b) g_bytes_unref(out_b);
        g_free(d->pad);
        g_free(d);
        return;
    }

    gsize       len;
    const char *geom_raw = g_bytes_get_data(out_b, &len);
    /* Strip newline */
    char geom[256];
    g_snprintf(geom, sizeof(geom), "%.*s",
               (int)(len > 0 && geom_raw[len-1] == '\n' ? len - 1 : len),
               geom_raw);
    g_bytes_unref(out_b);

    GSubprocessLauncher *launcher = maak_launcher(G_SUBPROCESS_FLAGS_NONE);
    GSubprocess         *grim     = g_subprocess_launcher_spawn(
        launcher, &err, "grim", "-g", geom, d->pad, NULL);
    g_object_unref(launcher);

    if (!grim) {
        if (err) g_error_free(err);
        gtk_window_present(d->app->window);
        g_free(d->pad);
        g_free(d);
        return;
    }
    g_subprocess_wait_async(grim, NULL, on_grim_regio_klaar, d);
}

static gboolean start_regio(gpointer user_data) {
    CaptureData         *d       = user_data;
    GSubprocessLauncher *launcher = maak_launcher(G_SUBPROCESS_FLAGS_STDOUT_PIPE);
    GError              *err     = NULL;
    GSubprocess         *slurp   = g_subprocess_launcher_spawn(
        launcher, &err, "slurp", NULL);
    g_object_unref(launcher);
    if (!slurp) {
        if (err) g_error_free(err);
        gtk_window_present(d->app->window);
        g_free(d->pad);
        g_free(d);
        return G_SOURCE_REMOVE;
    }
    g_subprocess_communicate_async(slurp, NULL, NULL, on_slurp_klaar, d);
    return G_SOURCE_REMOVE;
}

/* ═══════════════════════════════════════════════════════════
   DELAY wrapper
   ═══════════════════════════════════════════════════════════ */
typedef struct { AppState *app; char *pad; int modus; } DelayData;

static gboolean na_vertraging(gpointer user_data) {
    DelayData   *dd = user_data;
    CaptureData *cd = g_new(CaptureData, 1);
    cd->app = dd->app;
    cd->pad = g_strdup(dd->pad);

    gtk_window_minimize(dd->app->window);

    if (dd->modus == 1)   /* Regio */
        g_timeout_add(300, start_regio, cd);
    else                  /* Volledig / Venster */
        g_timeout_add(300, start_volledig, cd);

    g_free(dd->pad);
    g_free(dd);
    return G_SOURCE_REMOVE;
}

/* ═══════════════════════════════════════════════════════════
   Screenshot knop handler
   ═══════════════════════════════════════════════════════════ */
static void on_screenshot_knop(GtkButton *btn, gpointer user_data) {
    AppState *app      = user_data;
    int       modus    = (int)gtk_drop_down_get_selected(app->modus_dropdown);
    int       vertr    = (int)gtk_spin_button_get_value(app->vertraging_spin);
    char     *pad      = genereer_bestandsnaam(app->opslag_map);

    if (vertr > 0) {
        char *markup = g_strdup_printf(
            "<span color='orange'>Screenshot over %d seconde(n)...</span>", vertr);
        gtk_label_set_markup(app->status_label, markup);
        g_free(markup);
    }

    DelayData *dd = g_new(DelayData, 1);
    dd->app   = app;
    dd->pad   = pad;
    dd->modus = modus;

    if (vertr > 0)
        g_timeout_add_seconds(vertr, na_vertraging, dd);
    else
        na_vertraging(dd);

    (void)btn;
}

/* ═══════════════════════════════════════════════════════════
   GtkApplication activate
   ═══════════════════════════════════════════════════════════ */
static void apply_dark_theme(void) {
    GtkSettings *settings = gtk_settings_get_default();
    g_object_set(settings, "gtk-application-prefer-dark-theme", TRUE, NULL);
}

static void activate(GtkApplication *gapp, gpointer user_data) {
    AppState *app = g_new0(AppState, 1);

    /* Dark mode */
    apply_dark_theme();

    /* Opslag map */
    g_snprintf(app->opslag_map, PATH_MAX, "%s/Pictures/Screenshots",
               g_get_home_dir());
    g_mkdir_with_parents(app->opslag_map, 0755);

    /* Venster */
    app->window = GTK_WINDOW(gtk_application_window_new(gapp));
    gtk_window_set_title(app->window, "Screenshot Tool");
    gtk_window_set_default_size(app->window, 600, 540);

    /* Notebook */
    app->notebook = GTK_NOTEBOOK(gtk_notebook_new());

    GtkWidget *tab1 = build_tab_maak(app);
    GtkWidget *tab2 = build_tab_galerij(app);

    gtk_notebook_append_page(app->notebook, tab1,
                             gtk_label_new("Maak Screenshot"));
    gtk_notebook_append_page(app->notebook, tab2,
                             gtk_label_new("Galerij"));

    /* Screenshot knop signaal aansluiten */
    GtkWidget *ss_btn = g_object_get_data(G_OBJECT(tab1), "ss_btn");
    g_signal_connect(ss_btn, "clicked", G_CALLBACK(on_screenshot_knop), app);

    /* Hoofd layout: notebook + sluit knop */
    GtkWidget *hoofd = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(hoofd), GTK_WIDGET(app->notebook));

    GtkWidget *sluit = gtk_button_new_with_label("Afsluiten");
    gtk_widget_add_css_class(sluit, "destructive-action");
    gtk_widget_set_margin_top(sluit, 6);
    gtk_widget_set_margin_bottom(sluit, 6);
    gtk_widget_set_margin_start(sluit, 12);
    gtk_widget_set_margin_end(sluit, 12);
    g_signal_connect_swapped(sluit, "clicked", G_CALLBACK(gtk_window_close), app->window);
    gtk_box_append(GTK_BOX(hoofd), sluit);

    gtk_window_set_child(app->window, hoofd);
    gtk_window_present(app->window);
    (void)user_data;
}

int main(int argc, char **argv) {
    GtkApplication *gapp = gtk_application_new(
        "nl.chester.screenshot-tool", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gapp, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(gapp), argc, argv);
    g_object_unref(gapp);
    return status;
}
