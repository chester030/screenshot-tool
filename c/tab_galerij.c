#include "tab_galerij.h"
#include "utils.h"
#include <string.h>
#include <glib/gstdio.h>

/* ── Viewer venster ─────────────────────────────────────── */
static void open_viewer(const char *pad, GtkWindow *parent) {
    GtkWidget *viewer = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(viewer), g_path_get_basename(pad));
    gtk_window_set_default_size(GTK_WINDOW(viewer), 900, 680);
    gtk_window_set_transient_for(GTK_WINDOW(viewer), parent);

    GtkWidget *box   = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *scroll = gtk_scrolled_window_new();
    GtkWidget *pic   = gtk_picture_new_for_filename(pad);
    gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
    gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), pic);

    GtkWidget *sluit = gtk_button_new_with_label("Sluiten");
    g_signal_connect_swapped(sluit, "clicked", G_CALLBACK(gtk_window_close), viewer);
    gtk_widget_set_margin_top(sluit, 6);
    gtk_widget_set_margin_bottom(sluit, 6);

    gtk_box_append(GTK_BOX(box), scroll);
    gtk_box_append(GTK_BOX(box), sluit);
    gtk_window_set_child(GTK_WINDOW(viewer), box);
    gtk_window_present(GTK_WINDOW(viewer));
}

/* ── Kopieer naar klembord ──────────────────────────────── */
static void kopieer_naar_klembord(const char *pad, AppState *app) {
    GError    *err    = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file(pad, &err);
    if (!pixbuf) {
        toon_fout(app->window, err->message);
        g_error_free(err);
        return;
    }
    GdkDisplay       *display  = gtk_widget_get_display(GTK_WIDGET(app->window));
    GdkClipboard     *clipboard = gdk_display_get_clipboard(display);
    GdkContentProvider *prov   = gdk_content_provider_new_typed(GDK_TYPE_PIXBUF, pixbuf);
    gdk_clipboard_set_content(clipboard, prov);
    g_object_unref(prov);
    g_object_unref(pixbuf);

    /* status in galerij tonen */
    char *naam = g_path_get_basename(pad);
    char *tekst = g_strdup_printf("Gekopieerd: %s", naam);
    gtk_label_set_text(app->galerij_info_label, tekst);
    g_free(tekst);
    g_free(naam);
}

/* ── Context menu acties ────────────────────────────────── */
static void on_verwijder_bevestigd(GObject *dlg, GAsyncResult *res, gpointer user_data) {
    AppState *app = user_data;
    int keuze = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(dlg), res, NULL);
    if (keuze == 1 && app->context_pad) {
        g_remove(app->context_pad);
        herlaad_galerij(app);
    }
}

static void on_menu_actie(GSimpleAction *action, GVariant *param G_GNUC_UNUSED, gpointer user_data) {
    AppState   *app  = user_data;
    const char *naam = g_action_get_name(G_ACTION(action));
    const char *pad  = app->context_pad;
    if (!pad) return;

    if (g_str_equal(naam, "openen")) {
        open_viewer(pad, app->window);
    } else if (g_str_equal(naam, "kopieer")) {
        kopieer_naar_klembord(pad, app);
    } else if (g_str_equal(naam, "verwijder")) {
        char *bericht = g_strdup_printf("Wil je '%s' verwijderen?", g_path_get_basename(pad));
        GtkAlertDialog *dlg = gtk_alert_dialog_new("%s", bericht);
        const char *knoppen[] = {"Annuleren", "Verwijderen", NULL};
        gtk_alert_dialog_set_buttons(dlg, knoppen);
        gtk_alert_dialog_set_default_button(dlg, 0);
        gtk_alert_dialog_set_cancel_button(dlg, 0);
        gtk_alert_dialog_choose(dlg, app->window, NULL, on_verwijder_bevestigd, app);
        g_object_unref(dlg);
        g_free(bericht);
    }
}

/* ── Klik handlers ──────────────────────────────────────── */
static void on_enkel_klik(GtkGestureClick *gesture, int n_press,
                          double x, double y, gpointer user_data) {
    GtkWidget  *child = user_data;
    AppState   *app   = g_object_get_data(G_OBJECT(child), "app");
    const char *pad   = g_object_get_data(G_OBJECT(child), "filepath");
    if (!pad || !app) return;

    if (n_press == 1) {
        kopieer_naar_klembord(pad, app);
    } else if (n_press == 2) {
        open_viewer(pad, app->window);
    }
    (void)gesture; (void)x; (void)y;
}

static void on_rechts_klik(GtkGestureClick *gesture, int n_press,
                           double x, double y, gpointer user_data) {
    GtkWidget  *child = user_data;
    AppState   *app   = g_object_get_data(G_OBJECT(child), "app");
    const char *pad   = g_object_get_data(G_OBJECT(child), "filepath");
    if (!pad || !app) return;

    g_free(app->context_pad);
    app->context_pad = g_strdup(pad);

    GdkRectangle rect = { (int)x, (int)y, 1, 1 };
    gtk_popover_set_pointing_to(GTK_POPOVER(app->context_menu), &rect);
    gtk_popover_popup(GTK_POPOVER(app->context_menu));
    (void)gesture; (void)n_press;
}

/* ── Thumbnail widget bouwen ────────────────────────────── */
static GtkWidget *maak_thumbnail(AppState *app, const char *pad) {
    GError    *err    = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file_at_scale(pad, 120, 90, TRUE, &err);
    if (!pixbuf) {
        if (err) g_error_free(err);
        return NULL;
    }

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_margin_top(box, 4);
    gtk_widget_set_margin_bottom(box, 4);
    gtk_widget_set_margin_start(box, 4);
    gtk_widget_set_margin_end(box, 4);

    GdkTexture *texture = gdk_texture_new_for_pixbuf(pixbuf);
    g_object_unref(pixbuf);
    GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(texture));
    gtk_widget_set_size_request(pic, 120, 90);
    gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
    g_object_unref(texture);

    char *naam = g_path_get_basename(pad);
    GtkWidget *lbl = gtk_label_new(naam);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(lbl), 16);
    g_free(naam);

    gtk_box_append(GTK_BOX(box), pic);
    gtk_box_append(GTK_BOX(box), lbl);

    g_object_set_data_full(G_OBJECT(box), "filepath", g_strdup(pad), g_free);
    g_object_set_data(G_OBJECT(box), "app", app);

    /* Enkel + dubbelklik */
    GtkGesture *klik = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(klik), 1);
    g_signal_connect(klik, "pressed", G_CALLBACK(on_enkel_klik), box);
    gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(klik));

    /* Rechts-klik */
    GtkGesture *rklik = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(rklik), 3);
    g_signal_connect(rklik, "pressed", G_CALLBACK(on_rechts_klik), box);
    gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(rklik));

    return box;
}

/* ── Sorteren op mtime (nieuwste eerst) ─────────────────── */
typedef struct { char *pad; gint64 mtime; } BestandInfo;

static int vergelijk_mtime(gconstpointer a, gconstpointer b) {
    const BestandInfo *ia = a, *ib = b;
    return (ib->mtime > ia->mtime) - (ib->mtime < ia->mtime);
}

/* ── Galerij herladen ───────────────────────────────────── */
static gboolean bezig_met_herladen = FALSE;

void herlaad_galerij(AppState *app) {
    if (bezig_met_herladen) return;
    bezig_met_herladen = TRUE;

    /* Verwijder bestaande kinderen via index — veilig en zonder loop-bug */
    GtkFlowBoxChild *kind;
    while ((kind = gtk_flow_box_get_child_at_index(app->flow_box, 0)) != NULL)
        gtk_flow_box_remove(app->flow_box, GTK_WIDGET(kind));

    /* Verzamel bestanden */
    GDir *dir = g_dir_open(app->opslag_map, 0, NULL);
    if (!dir) return;

    GArray *bestanden = g_array_new(FALSE, FALSE, sizeof(BestandInfo));
    const char *naam;
    while ((naam = g_dir_read_name(dir))) {
        if (!g_str_has_suffix(naam, ".png") && !g_str_has_suffix(naam, ".jpg"))
            continue;
        char *pad = g_build_filename(app->opslag_map, naam, NULL);
        GStatBuf st;
        if (g_stat(pad, &st) == 0) {
            BestandInfo bi = { pad, (gint64)st.st_mtime };
            g_array_append_val(bestanden, bi);
        } else {
            g_free(pad);
        }
    }
    g_dir_close(dir);

    g_array_sort(bestanden, vergelijk_mtime);

    for (guint i = 0; i < bestanden->len; i++) {
        BestandInfo *bi = &g_array_index(bestanden, BestandInfo, i);
        GtkWidget *thumb = maak_thumbnail(app, bi->pad);
        if (thumb)
            gtk_flow_box_insert(app->flow_box, thumb, -1);
        g_free(bi->pad);
    }
    g_array_free(bestanden, TRUE);

    /* Info label */
    GtkWidget *kind2 = gtk_widget_get_first_child(GTK_WIDGET(app->flow_box));
    int aantal = 0;
    while (kind2) { aantal++; kind2 = gtk_widget_get_next_sibling(kind2); }
    char *info = g_strdup_printf(
        "%d screenshot(s)  |  Klik = kopiëren  |  Dubbelklik = openen", aantal);
    gtk_label_set_text(app->galerij_info_label, info);
    g_free(info);

    bezig_met_herladen = FALSE;
}

/* ── Directory watcher ──────────────────────────────────── */
static void on_dir_gewijzigd(GFileMonitor *mon, GFile *f, GFile *other,
                              GFileMonitorEvent ev, gpointer user_data) {
    AppState *app = user_data;
    if (ev == G_FILE_MONITOR_EVENT_CREATED  ||
        ev == G_FILE_MONITOR_EVENT_DELETED  ||
        ev == G_FILE_MONITOR_EVENT_MOVED_IN ||
        ev == G_FILE_MONITOR_EVENT_MOVED_OUT)
        herlaad_galerij(app);
    (void)mon; (void)f; (void)other;
}

/* ── Tab bouwen ─────────────────────────────────────────── */
GtkWidget *build_tab_galerij(AppState *app) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_top(box, 6);
    gtk_widget_set_margin_bottom(box, 6);
    gtk_widget_set_margin_start(box, 6);
    gtk_widget_set_margin_end(box, 6);

    /* Vernieuwen knop */
    GtkWidget *btn = gtk_button_new_with_label("Vernieuwen");
    g_signal_connect_swapped(btn, "clicked", G_CALLBACK(herlaad_galerij), app);
    gtk_box_append(GTK_BOX(box), btn);

    /* FlowBox in ScrolledWindow */
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    app->flow_box = GTK_FLOW_BOX(gtk_flow_box_new());
    gtk_flow_box_set_max_children_per_line(app->flow_box, 10);
    gtk_flow_box_set_min_children_per_line(app->flow_box, 1);
    gtk_flow_box_set_selection_mode(app->flow_box, GTK_SELECTION_NONE);
    gtk_flow_box_set_homogeneous(app->flow_box, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll),
                                  GTK_WIDGET(app->flow_box));
    gtk_box_append(GTK_BOX(box), scroll);

    /* Info label */
    app->galerij_info_label = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_margin_top(GTK_WIDGET(app->galerij_info_label), 4);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(app->galerij_info_label));

    /* Context menu */
    GSimpleActionGroup *ag = g_simple_action_group_new();
    struct { const char *naam; } acties[] = {{"openen"},{"kopieer"},{"verwijder"}};
    for (int i = 0; i < 3; i++) {
        GSimpleAction *a = g_simple_action_new(acties[i].naam, NULL);
        g_signal_connect(a, "activate", G_CALLBACK(on_menu_actie), app);
        g_action_map_add_action(G_ACTION_MAP(ag), G_ACTION(a));
        g_object_unref(a);
    }
    gtk_widget_insert_action_group(GTK_WIDGET(app->flow_box), "ctx", G_ACTION_GROUP(ag));

    GMenu *menu = g_menu_new();
    g_menu_append(menu, "Openen",              "ctx.openen");
    g_menu_append(menu, "Kopieer naar klembord","ctx.kopieer");
    g_menu_append(menu, "Verwijderen",         "ctx.verwijder");

    app->context_menu = GTK_POPOVER_MENU(gtk_popover_menu_new_from_model(G_MENU_MODEL(menu)));
    gtk_widget_set_parent(GTK_WIDGET(app->context_menu), GTK_WIDGET(app->flow_box));
    g_object_unref(menu);

    /* Directory watcher */
    GFile *gdir = g_file_new_for_path(app->opslag_map);
    app->dir_monitor = g_file_monitor_directory(gdir, G_FILE_MONITOR_WATCH_MOVES, NULL, NULL);
    g_signal_connect(app->dir_monitor, "changed", G_CALLBACK(on_dir_gewijzigd), app);
    g_object_unref(gdir);

    herlaad_galerij(app);
    return box;
}
