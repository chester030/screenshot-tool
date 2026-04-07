#include "tab_maak.h"
#include "utils.h"

/* ── Map kiezen ─────────────────────────────────────────── */
static void on_map_gekozen(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *app = user_data;
    GError   *err = NULL;
    GFile    *f   = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(src), res, &err);
    if (f) {
        char *pad = g_file_get_path(f);
        g_strlcpy(app->opslag_map, pad, PATH_MAX);
        gtk_label_set_text(app->map_label, pad);
        g_free(pad);
        g_object_unref(f);
    }
    if (err) g_error_free(err);
}

static void on_map_knop(GtkButton *btn, gpointer user_data) {
    AppState       *app    = user_data;
    GtkFileDialog  *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, "Kies map");
    GFile *huidig = g_file_new_for_path(app->opslag_map);
    gtk_file_dialog_set_initial_folder(dialog, huidig);
    g_object_unref(huidig);
    gtk_file_dialog_select_folder(dialog, app->window, NULL, on_map_gekozen, app);
    g_object_unref(dialog);
    (void)btn;
}

/* ── Tab bouwen ─────────────────────────────────────────── */
GtkWidget *build_tab_maak(AppState *app) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 20);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);

    /* Modus */
    GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(r1), gtk_label_new("Modus:"));
    const char *modi[] = {"Volledig scherm", "Regio selecteren", "Venster", NULL};
    GtkWidget  *dd = gtk_drop_down_new_from_strings(modi);
    gtk_widget_set_hexpand(dd, TRUE);
    app->modus_dropdown = GTK_DROP_DOWN(dd);
    gtk_box_append(GTK_BOX(r1), dd);
    gtk_box_append(GTK_BOX(box), r1);

    /* Vertraging */
    GtkWidget *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(r2), gtk_label_new("Vertraging (sec):"));
    GtkWidget *spin = gtk_spin_button_new_with_range(0, 30, 1);
    gtk_widget_set_hexpand(spin, TRUE);
    app->vertraging_spin = GTK_SPIN_BUTTON(spin);
    gtk_box_append(GTK_BOX(r2), spin);
    gtk_box_append(GTK_BOX(box), r2);

    /* Opslag map */
    GtkWidget *r3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *map_lbl = gtk_label_new(app->opslag_map);
    gtk_label_set_ellipsize(GTK_LABEL(map_lbl), PANGO_ELLIPSIZE_MIDDLE);
    gtk_widget_set_hexpand(map_lbl, TRUE);
    gtk_label_set_xalign(GTK_LABEL(map_lbl), 0);
    app->map_label = GTK_LABEL(map_lbl);
    GtkWidget *map_btn = gtk_button_new_with_label("Map...");
    g_signal_connect(map_btn, "clicked", G_CALLBACK(on_map_knop), app);
    gtk_box_append(GTK_BOX(r3), map_lbl);
    gtk_box_append(GTK_BOX(r3), map_btn);
    gtk_box_append(GTK_BOX(box), r3);

    /* Screenshot knop */
    GtkWidget *ss_btn = gtk_button_new_with_label("Maak Screenshot");
    gtk_widget_add_css_class(ss_btn, "suggested-action");
    gtk_widget_set_size_request(ss_btn, -1, 44);
    /* signaal wordt aangesloten in main.c */
    g_object_set_data(G_OBJECT(box), "ss_btn", ss_btn);
    gtk_box_append(GTK_BOX(box), ss_btn);

    /* Status label */
    GtkWidget *status = gtk_label_new("Klaar");
    gtk_label_set_use_markup(GTK_LABEL(status), TRUE);
    app->status_label = GTK_LABEL(status);
    gtk_box_append(GTK_BOX(box), status);

    /* Preview */
    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_widget_set_size_request(frame, -1, 130);
    GtkWidget *pic = gtk_picture_new();
    gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
    gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
    app->preview_picture = GTK_PICTURE(pic);
    gtk_frame_set_child(GTK_FRAME(frame), pic);
    gtk_box_append(GTK_BOX(box), frame);

    return box;
}
