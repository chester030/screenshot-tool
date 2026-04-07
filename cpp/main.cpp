#include <gtk/gtk.h>
#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <glib/gstdio.h>

namespace fs = std::filesystem;

struct AppState {
    GtkWindow      *window;
    GtkNotebook    *notebook;
    fs::path        opslag_map;
    GtkDropDown    *modus_dropdown;
    GtkSpinButton  *vertraging_spin;
    GtkLabel       *status_label;
    GtkPicture     *preview_picture;
    GtkFlowBox     *flow_box;
    GtkLabel       *galerij_info_label;
    GFileMonitor   *dir_monitor;
    bool            herlaad_bezig = false;
};

std::string genereer_bestandsnaam(const fs::path& dir) {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d_%H-%M-%S");
    return (dir / ("screenshot_" + ss.str() + ".png")).string();
}

void apply_dark_theme() {
    GtkSettings *settings = gtk_settings_get_default();
    g_object_set(settings, "gtk-application-prefer-dark-theme", TRUE, NULL);
}

static void on_thumbnail_klik(GtkGestureClick *gesture, int n_press,
                              double x, double y, gpointer user_data) {
    AppState *app = (AppState*)user_data;
    (void)gesture; (void)n_press; (void)x; (void)y;
    (void)app;
}

void herlaad_galerij(AppState *app) {
    if (app->herlaad_bezig) return;
    app->herlaad_bezig = true;

    GtkFlowBoxChild *kind;
    while ((kind = gtk_flow_box_get_child_at_index(app->flow_box, 0)) != NULL)
        gtk_flow_box_remove(app->flow_box, GTK_WIDGET(kind));

    std::vector<std::pair<fs::path, int64_t>> bestanden;
    try {
        for (const auto& entry : fs::directory_iterator(app->opslag_map)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            if (ext != ".png" && ext != ".jpg") continue;
            auto mtime = fs::last_write_time(entry).time_since_epoch().count();
            bestanden.emplace_back(entry.path(), mtime);
        }
    } catch (...) {}

    std::sort(bestanden.begin(), bestanden.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    for (const auto& [pad, mtime] : bestanden) {
        GError *err = NULL;
        GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file_at_scale(
            pad.c_str(), 120, 90, TRUE, &err);
        if (!pixbuf) {
            if (err) g_error_free(err);
            continue;
        }

        GdkTexture *texture = gdk_texture_new_for_pixbuf(pixbuf);
        GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(texture));
        gtk_widget_set_size_request(pic, 120, 90);
        gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);

        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_margin_top(box, 4);
        gtk_widget_set_margin_bottom(box, 4);
        gtk_widget_set_margin_start(box, 4);
        gtk_widget_set_margin_end(box, 4);
        gtk_box_append(GTK_BOX(box), pic);

        GtkWidget *lbl = gtk_label_new(pad.filename().c_str());
        gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(lbl), 16);
        gtk_box_append(GTK_BOX(box), lbl);

        g_object_set_data_full(G_OBJECT(box), "filepath",
                               g_strdup(pad.c_str()), g_free);

        GtkGesture *klik = gtk_gesture_click_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(klik), 1);
        g_signal_connect(klik, "pressed", G_CALLBACK(on_thumbnail_klik), app);
        gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(klik));

        gtk_flow_box_insert(app->flow_box, box, -1);
        g_object_unref(texture);
        g_object_unref(pixbuf);
    }

    std::string info = std::to_string(bestanden.size()) +
        " screenshot(s)  |  Klik = kopiëren";
    gtk_label_set_text(app->galerij_info_label, info.c_str());
    app->herlaad_bezig = false;
}

static void on_dir_gewijzigd(GFileMonitor *mon, GFile *f, GFile *other,
                             GFileMonitorEvent ev, gpointer user_data) {
    AppState *app = (AppState*)user_data;
    if (ev == G_FILE_MONITOR_EVENT_CREATED || ev == G_FILE_MONITOR_EVENT_DELETED)
        herlaad_galerij(app);
    (void)mon; (void)f; (void)other;
}

typedef struct { AppState* app; std::string pad; } CaptureData;

static void on_grim_klaar(GObject *src, GAsyncResult *res, gpointer user_data) {
    CaptureData *data = (CaptureData*)user_data;
    AppState *app = data->app;

    GError *err = NULL;
    g_subprocess_wait_finish(G_SUBPROCESS(src), res, &err);

    if (!err && g_subprocess_get_exit_status(G_SUBPROCESS(src)) == 0) {
        herlaad_galerij(app);
        gtk_notebook_set_current_page(app->notebook, 1);
    }

    gtk_window_present(app->window);
    g_object_unref(src);
    delete data;
    if (err) g_error_free(err);
}

static gboolean start_capture(gpointer user_data) {
    CaptureData *data = (CaptureData*)user_data;
    AppState *app = data->app;

    GSubprocessLauncher *launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_setenv(launcher, "WAYLAND_DISPLAY", "wayland-0", TRUE);
    g_subprocess_launcher_setenv(launcher, "XDG_RUNTIME_DIR",
                                 g_getenv("XDG_RUNTIME_DIR"), TRUE);

    GError *err = NULL;
    GSubprocess *proc = g_subprocess_launcher_spawn(
        launcher, &err, "grim", data->pad.c_str(), NULL);
    g_object_unref(launcher);

    if (!proc) {
        delete data;
        if (err) g_error_free(err);
        gtk_window_present(app->window);
        return G_SOURCE_REMOVE;
    }

    g_subprocess_wait_async(proc, NULL, on_grim_klaar, data);
    return G_SOURCE_REMOVE;
}

static void on_screenshot_knop(GtkButton *btn, gpointer user_data) {
    AppState *app = (AppState*)user_data;
    int vertr = gtk_spin_button_get_value_as_int(app->vertraging_spin);
    gtk_window_minimize(app->window);
    CaptureData *data = new CaptureData{app, genereer_bestandsnaam(app->opslag_map)};
    if (vertr > 0)
        g_timeout_add_seconds(vertr, start_capture, data);
    else
        start_capture(data);
    (void)btn;
}

GtkWidget *build_tab_maak(AppState *app) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 20);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);

    GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(r1), gtk_label_new("Modus:"));
    const char *modi[] = {"Volledig scherm", "Regio selecteren", "Venster", NULL};
    GtkWidget *dd = gtk_drop_down_new_from_strings(modi);
    gtk_widget_set_hexpand(dd, TRUE);
    app->modus_dropdown = GTK_DROP_DOWN(dd);
    gtk_box_append(GTK_BOX(r1), dd);
    gtk_box_append(GTK_BOX(box), r1);

    GtkWidget *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(r2), gtk_label_new("Vertraging (sec):"));
    GtkWidget *spin = gtk_spin_button_new_with_range(0, 30, 1);
    gtk_widget_set_hexpand(spin, TRUE);
    app->vertraging_spin = GTK_SPIN_BUTTON(spin);
    gtk_box_append(GTK_BOX(r2), spin);
    gtk_box_append(GTK_BOX(box), r2);

    GtkWidget *ss_btn = gtk_button_new_with_label("Maak Screenshot");
    gtk_widget_add_css_class(ss_btn, "suggested-action");
    gtk_widget_set_size_request(ss_btn, -1, 44);
    g_signal_connect(ss_btn, "clicked", G_CALLBACK(on_screenshot_knop), app);
    gtk_box_append(GTK_BOX(box), ss_btn);

    GtkWidget *status = gtk_label_new("Klaar");
    gtk_label_set_use_markup(GTK_LABEL(status), TRUE);
    app->status_label = GTK_LABEL(status);
    gtk_box_append(GTK_BOX(box), status);

    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_widget_set_size_request(frame, -1, 130);
    GtkWidget *pic = gtk_picture_new();
    gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
    app->preview_picture = GTK_PICTURE(pic);
    gtk_frame_set_child(GTK_FRAME(frame), pic);
    gtk_box_append(GTK_BOX(box), frame);

    return box;
}

GtkWidget *build_tab_galerij(AppState *app) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_top(box, 6);
    gtk_widget_set_margin_bottom(box, 6);
    gtk_widget_set_margin_start(box, 6);
    gtk_widget_set_margin_end(box, 6);

    GtkWidget *btn = gtk_button_new_with_label("Vernieuwen");
    g_signal_connect_swapped(btn, "clicked", G_CALLBACK(herlaad_galerij), app);
    gtk_box_append(GTK_BOX(box), btn);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    app->flow_box = GTK_FLOW_BOX(gtk_flow_box_new());
    gtk_flow_box_set_max_children_per_line(app->flow_box, 10);
    gtk_flow_box_set_homogeneous(app->flow_box, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll),
                                  GTK_WIDGET(app->flow_box));
    gtk_box_append(GTK_BOX(box), scroll);

    app->galerij_info_label = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_margin_top(GTK_WIDGET(app->galerij_info_label), 4);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(app->galerij_info_label));

    herlaad_galerij(app);
    return box;
}

static void activate(GtkApplication *gapp, gpointer user_data) {
    AppState *app = new AppState();
    apply_dark_theme();

    app->opslag_map = fs::path(g_get_home_dir()) / "Pictures" / "Screenshots";
    fs::create_directories(app->opslag_map);

    app->window = GTK_WINDOW(gtk_application_window_new(gapp));
    gtk_window_set_title(app->window, "Screenshot Tool (C++)");
    gtk_window_set_default_size(app->window, 600, 540);

    app->notebook = GTK_NOTEBOOK(gtk_notebook_new());
    GtkWidget *tab1 = build_tab_maak(app);
    GtkWidget *tab2 = build_tab_galerij(app);

    gtk_notebook_append_page(app->notebook, tab1,
                             gtk_label_new("Maak Screenshot"));
    gtk_notebook_append_page(app->notebook, tab2,
                             gtk_label_new("Galerij"));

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

    GFile *gdir = g_file_new_for_path(app->opslag_map.c_str());
    app->dir_monitor = g_file_monitor_directory(gdir, G_FILE_MONITOR_WATCH_MOVES, NULL, NULL);
    g_signal_connect(app->dir_monitor, "changed", G_CALLBACK(on_dir_gewijzigd), app);
    g_object_unref(gdir);

    gtk_window_present(app->window);
    (void)user_data;
}

int main(int argc, char **argv) {
    GtkApplication *gapp = gtk_application_new(
        "nl.chester.screenshot-tool-cpp", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gapp, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(gapp), argc, argv);
    g_object_unref(gapp);
    return status;
}
