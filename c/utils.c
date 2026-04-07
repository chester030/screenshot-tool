#include "utils.h"
#include <time.h>
#include <stdio.h>

char *genereer_bestandsnaam(const char *opslag_map) {
    time_t nu = time(NULL);
    struct tm *t = localtime(&nu);
    char tijdstip[32];
    strftime(tijdstip, sizeof(tijdstip), "%Y-%m-%d_%H-%M-%S", t);
    return g_strdup_printf("%s/screenshot_%s.png", opslag_map, tijdstip);
}

void toon_fout(GtkWindow *parent, const char *bericht) {
    GtkAlertDialog *dlg = gtk_alert_dialog_new("Fout: %s", bericht);
    gtk_alert_dialog_show(dlg, parent);
    g_object_unref(dlg);
}
