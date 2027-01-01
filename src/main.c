#include "profile.h"
#include <gtk/gtk.h>

static Profile app;
static GtkWidget *window,*primary,*open_button,*status,*spinner,*font_label;
static int active;
static gboolean setup;

static void update(const char *msg) {
    gtk_label_set_text(GTK_LABEL(status),msg);
    gtk_widget_set_sensitive(primary,!setup && !active && app.version);
    gtk_button_set_label(GTK_BUTTON(primary),!app.ready?"Set up profile":active?"Session active":"Launch Photoshop");
    gtk_widget_set_sensitive(open_button,!setup && app.ready && app.version);
    gtk_label_set_text(GTK_LABEL(font_label),app.fallback?"Segoe UI  →  Tahoma":"No Tahoma fallback detected");
    gtk_widget_set_visible(spinner,setup);
    if (setup) gtk_spinner_start(GTK_SPINNER(spinner));
    else gtk_spinner_stop(GTK_SPINNER(spinner));
}

static void finished(GObject *obj,GAsyncResult *res,gpointer unused) {
    g_autoptr(GError) e = NULL;
    g_subprocess_wait_check_finish(G_SUBPROCESS(obj),res,&e);
    active--;
    update(e?"Wine returned an error. See session logs.":active?"Session active":"Session ended");
}

static void launch(const char *file) {
    g_autoptr(GError) e = NULL;
    g_autoptr(GSubprocess) child = profile_launch(&app,file,&e);
    if (!child) { update(e->message); return; }
    active++;
    update("Wine started. Photoshop may take a minute to load.");
    g_subprocess_wait_check_async(child,NULL,finished,NULL);
}

static void clone_task(GTask *t,gpointer src,gpointer data,GCancellable *c) {
    GError *e = NULL;
    if (profile_setup(&app,&e)) g_task_return_boolean(t,TRUE);
    else g_task_return_error(t,e);
}

static void cloned(GObject *obj,GAsyncResult *res,gpointer unused) {
    g_autoptr(GError) e = NULL;
    g_task_propagate_boolean(G_TASK(res),&e);
    profile_clear(&app);
    profile_init(&app);
    setup = FALSE;
    update(e?e->message:"Profile ready");
}

static void start(GtkButton *button,gpointer unused) {
    if (app.ready) { launch(NULL); return; }
    setup = TRUE;
    update("Waiting for the original session to close, then copying…");
    g_autoptr(GTask) task = g_task_new(NULL,NULL,cloned,NULL);
    g_task_run_in_thread(task,clone_task);
}

static void choose(GtkButton *button,gpointer unused) {
    GtkFileChooserNative *dialog = gtk_file_chooser_native_new("Open in Photoshop",GTK_WINDOW(window),
        GTK_FILE_CHOOSER_ACTION_OPEN,"Open","Cancel");
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        g_autofree char *file = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        if (file) launch(file);
    }
    g_object_unref(dialog);
}

static void logs(GtkButton *button,gpointer unused) {
    g_autoptr(GError) e = NULL;
    if (g_mkdir_with_parents(app.logs,0700)) { update("Unable to create log directory"); return; }
    g_autofree char *uri = g_filename_to_uri(app.logs,NULL,&e);
    if (!uri || !gtk_show_uri_on_window(GTK_WINDOW(window),uri,GDK_CURRENT_TIME,&e)) update(e->message);
}

static GtkWidget *box(GtkWidget *parent,GtkOrientation orientation,int spacing,const char *name) {
    GtkWidget *w = gtk_box_new(orientation,spacing);
    gtk_widget_set_name(w,name);
    gtk_container_add(GTK_CONTAINER(parent),w);
    return w;
}

static GtkWidget *label(GtkWidget *parent,const char *text,const char *name) {
    GtkWidget *w = gtk_label_new(text);
    gtk_widget_set_name(w,name);
    gtk_widget_set_halign(w,GTK_ALIGN_START);
    gtk_widget_set_valign(w,GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(parent),w);
    return w;
}

static GtkWidget *button(GtkWidget *parent,const char *text,const char *name,GCallback cb) {
    GtkWidget *w = gtk_button_new_with_label(text);
    gtk_widget_set_name(w,name);
    g_signal_connect(w,"clicked",cb,NULL);
    gtk_container_add(GTK_CONTAINER(parent),w);
    return w;
}

static gboolean closing(GtkWidget *w,GdkEvent *event,gpointer data) {
    return setup;
}

static int gui(void) {
    gtk_init(NULL,NULL);
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,
        "#shell{background:#151519;color:#f6f4f4;} #body{padding:24px;}"
        "#card{background:#232329;border:1px solid #38383e;border-radius:13px;padding:20px;}"
        "#title{font-size:22px;font-weight:800;} #name{font-size:19px;font-weight:700;}"
        "#muted{color:#bcbac4;font-size:13px;} #badge{color:#9ce5c1;background:#19372d;padding:5px 10px;border-radius:14px;}"
        "#icon{background:#102d48;color:#70caff;border:1px solid #23547b;padding:14px;border-radius:13px;font-size:23px;font-weight:800;}"
        "#tag{color:#ff9766;font-weight:bold;letter-spacing:1px;font-size:11px;}"
        "button{background:#34343d;color:#fff;border:1px solid #484851;border-radius:8px;padding:7px 15px;box-shadow:none;text-shadow:none;}"
        "button:hover{background:#474750;} #go{background:#e95420;border-color:#f66b39;font-weight:bold;}"
        "#go:hover{background:#f36937;} button:disabled,#go:disabled{background:#303038;color:#999;border-color:#414149;}"
        "#logs{background:transparent;border-color:transparent;color:#ffc09e;}#logs:hover{background:#34343d;}",-1,NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),GTK_STYLE_PROVIDER(css),
                                             GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_widget_set_name(window,"shell");
    gtk_window_set_title(GTK_WINDOW(window),APP_NAME);
    gtk_window_set_default_size(GTK_WINDOW(window),530,-1);
    gtk_window_set_icon_name(GTK_WINDOW(window),"kongx");
    g_signal_connect(window,"delete-event",G_CALLBACK(closing),NULL);
    g_signal_connect(window,"destroy",G_CALLBACK(gtk_main_quit),NULL);
    GtkWidget *body = box(window,GTK_ORIENTATION_VERTICAL,18,"body");
    GtkWidget *bar = box(body,GTK_ORIENTATION_HORIZONTAL,10,"bar");
    gtk_widget_set_hexpand(label(bar,APP_NAME,"title"),TRUE);
    button(bar,"Session logs","logs",G_CALLBACK(logs));
    GtkWidget *card = box(body,GTK_ORIENTATION_VERTICAL,17,"card");
    GtkWidget *top = box(card,GTK_ORIENTATION_HORIZONTAL,14,"top");
    label(top,"Ps","icon");
    GtkWidget *names = box(top,GTK_ORIENTATION_VERTICAL,4,"names");
    gtk_widget_set_hexpand(names,TRUE);
    gtk_widget_set_valign(names,GTK_ALIGN_CENTER);
    label(names,"Adobe Photoshop","name");
    label(names,"2020   /   64-bit","muted");
    label(top,"Offline","badge");
    gtk_container_add(GTK_CONTAINER(card),gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *details = box(card,GTK_ORIENTATION_HORIZONTAL,32,"details");
    GtkWidget *runtime = box(details,GTK_ORIENTATION_VERTICAL,5,"runtime");
    gtk_widget_set_hexpand(runtime,TRUE);
    label(runtime,"RUNTIME","tag");
    label(runtime,app.version?app.version:"Wine missing","value");
    GtkWidget *font = box(details,GTK_ORIENTATION_VERTICAL,5,"font");
    gtk_widget_set_valign(font,GTK_ALIGN_START);
    gtk_widget_set_valign(runtime,GTK_ALIGN_START);
    label(font,"FONT FALLBACK","tag");
    font_label = label(font,"","value");
    gtk_widget_set_size_request(font_label,162,-1);
    GtkWidget *actions = box(card,GTK_ORIENTATION_HORIZONTAL,10,"actions");
    primary = button(actions,"Launch Photoshop","go",G_CALLBACK(start));
    gtk_widget_set_hexpand(primary,TRUE);
    open_button = button(actions,"Open file…","open",G_CALLBACK(choose));
    GtkWidget *foot = box(body,GTK_ORIENTATION_HORIZONTAL,6,"foot");
    spinner = gtk_spinner_new();
    gtk_widget_set_no_show_all(spinner,TRUE);
    gtk_container_add(GTK_CONTAINER(foot),spinner);
    status = label(foot,"","muted");
    gtk_label_set_max_width_chars(GTK_LABEL(status),58);
    gtk_label_set_line_wrap(GTK_LABEL(status),TRUE);
    update(!app.version?"Install Wine to continue.":app.ready?"Ready  ·  Separate Photoshop profile":"Close Photoshop before setup. Allow about 6 GB for the copy.");
    gtk_widget_show_all(window);
    gtk_main();
    return 0;
}

int main(int argc,char **argv) {
    profile_init(&app);
    g_autoptr(GError) error = NULL;
    int rc = 0;
    if (argc == 1) rc = gui();
    else if (argc == 2 && !strcmp(argv[1],"--check")) {
        gboolean ok = app.ready && app.version && g_file_test("/usr/bin/bwrap",G_FILE_TEST_IS_EXECUTABLE);
        g_print("%s | %s | Photoshop 2020: %s | Tahoma fallback: %s\n",APP_NAME,
                app.version?app.version:"Wine missing",app.ready?"ready":"missing",app.fallback?"yes":"no");
        rc = !ok;
    } else if (argc == 2 && !strcmp(argv[1],"--setup")) {
        rc = !profile_setup(&app,&error);
    } else if (argc <= 3 && !strcmp(argv[1],"--launch")) {
        g_autoptr(GSubprocess) child = profile_launch(&app,argc==3?argv[2]:NULL,&error);
        rc = !child || !g_subprocess_wait_check(child,NULL,&error);
    } else {
        g_printerr("Usage: kongx [--check | --setup | --launch [file]]\n");
        rc = 2;
    }
    if (error) g_printerr("%s\n",error->message);
    profile_clear(&app);
    return rc;
}
