#pragma once
#include <gtk/gtk.h>
#include <limits.h>

typedef struct AppState {
    GtkWindow      *window;
    GtkNotebook    *notebook;
    char            opslag_map[PATH_MAX];

    /* Tab Maak Screenshot */
    GtkDropDown    *modus_dropdown;
    GtkSpinButton  *vertraging_spin;
    GtkLabel       *map_label;
    GtkLabel       *status_label;
    GtkPicture     *preview_picture;

    /* Tab Galerij */
    GtkFlowBox     *flow_box;
    GtkLabel       *galerij_info_label;
    GFileMonitor   *dir_monitor;
    GtkPopoverMenu *context_menu;
    char           *context_pad;   /* pad van rechts-geklikte thumbnail */
} AppState;

void na_opslaan(AppState *app, const char *pad);
