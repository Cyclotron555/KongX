#include "profile.h"
#include <errno.h>
#include <glib/gstdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>

static gboolean fail(GError **e, const char *message) {
    g_set_error_literal(e,G_IO_ERROR,G_IO_ERROR_FAILED,message);
    return FALSE;
}

static gboolean valid(const char *path) {
    const char *files[] = {PS_EXE,"user.reg","system.reg","userdef.reg",NULL};
    for (int i=0; files[i]; ++i) {
        g_autofree char *f = g_build_filename(path,files[i],NULL);
        if (!g_file_test(f,G_FILE_TEST_IS_REGULAR) || access(f,R_OK)) return FALSE;
    }
    return TRUE;
}

void profile_init(Profile *p) {
    p->root = g_build_filename(g_get_user_data_dir(),"kongx",NULL);
    /* Preserve the exact prefix path for earlier installations and running Wine sessions. */
    g_autofree char *legacy = g_build_filename(g_get_user_data_dir(),"winforge","photoshop-2020",NULL);
    if (!g_file_test(p->root,G_FILE_TEST_EXISTS) && g_file_test(legacy,G_FILE_TEST_IS_DIR)) {
        g_free(p->root);
        p->root = g_path_get_dirname(legacy);
    }
    p->prefix = g_build_filename(p->root,"photoshop-2020",NULL);
    p->logs = g_build_filename(g_get_user_state_dir(),"kongx","logs",NULL);
    p->exe = g_build_filename(p->prefix,PS_EXE,NULL);
    p->ready = valid(p->prefix);
    g_autofree char *reg = g_build_filename(p->prefix,"user.reg",NULL);
    g_autofree char *data = NULL;
    if (g_file_get_contents(reg,&data,NULL,NULL)) {
        char *section = strstr(data,"[Software\\\\Wine\\\\Fonts\\\\Replacements]");
        if (section) {
            char *end = strstr(section,"\n[");
            if (end) *end = 0;
            p->fallback = strstr(section,"\"Segoe UI\"=\"Tahoma\"") != NULL;
        }
    }
    int status;
    if (!g_spawn_command_line_sync("/usr/bin/wine --version",&p->version,NULL,&status,NULL)
        || status != 0) g_clear_pointer(&p->version,g_free);
    if (p->version) g_strstrip(p->version);
}

void profile_clear(Profile *p) {
    g_free(p->root); g_free(p->prefix); g_free(p->logs); g_free(p->exe); g_free(p->version);
    *p = (Profile){0};
}

static gboolean clone_prefix(Profile *p,GError **error) {
    if (g_file_test(p->prefix,G_FILE_TEST_EXISTS))
        return valid(p->prefix) || fail(error,"An incomplete profile already exists. Move it aside before setup.");
    g_autofree char *src = g_build_filename(g_get_home_dir(),"Applications","Photoshop2020","wineprefix",NULL);
    if (!valid(src)) return fail(error,"Photoshop 2020 was not found in ~/Applications/Photoshop2020/wineprefix.");
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_setenv(launcher,"WINEPREFIX",src,TRUE);
    g_autoptr(GSubprocess) wait = g_subprocess_launcher_spawn(launcher,error,"/usr/bin/wineserver","-w",NULL);
    if (!wait || !g_subprocess_wait_check(wait,NULL,error)) return FALSE;
    g_autofree char *stage = g_build_filename(p->root,".stage.XXXXXX",NULL);
    if (!g_mkdtemp(stage)) return fail(error,g_strerror(errno));
    g_autofree char *contents = g_build_filename(src,".",NULL);
    g_autoptr(GSubprocess) copy = g_subprocess_new(G_SUBPROCESS_FLAGS_NONE,error,
        "/usr/bin/cp","-a","--reflink=auto","--",contents,stage,NULL);
    if (!copy || !g_subprocess_wait_check(copy,NULL,error)) return FALSE;
    if (!valid(stage)) return fail(error,"Staged profile failed validation.");
    const char *regs[] = {"system.reg","user.reg","userdef.reg",NULL};
    for (int i=0;regs[i];++i) {
        g_autofree char *a = g_build_filename(src,regs[i],NULL);
        g_autofree char *b = g_build_filename(stage,regs[i],NULL);
        g_autoptr(GSubprocess) cmp = g_subprocess_new(G_SUBPROCESS_FLAGS_NONE,error,
            "/usr/bin/cmp","-s",a,b,NULL);
        if (!cmp || !g_subprocess_wait_check(cmp,NULL,error)) return FALSE;
    }
    if (g_chmod(stage,0700) || g_rename(stage,p->prefix)) return fail(error,g_strerror(errno));
    return TRUE;
}

gboolean profile_setup(Profile *p,GError **error) {
    if (g_mkdir_with_parents(p->root,0700)) return fail(error,g_strerror(errno));
    g_autofree char *path = g_build_filename(p->root,"setup.lock",NULL);
    int fd = g_open(path,O_CREAT|O_RDWR|O_CLOEXEC,0600);
    if (fd<0) return fail(error,g_strerror(errno));
    gboolean ok = flock(fd,LOCK_EX|LOCK_NB)==0 ? clone_prefix(p,error) : fail(error,"Setup is already running.");
    close(fd);
    return ok;
}

GSubprocess *profile_launch(Profile *p,const char *file,GError **error) {
    if (!p->ready || !p->version) {
        fail(error,"Check the Wine installation and run profile setup first.");
        return NULL;
    }
    g_autofree char *path = NULL;
    if (file) {
        path = g_canonicalize_filename(file,NULL);
        if (!g_file_test(path,G_FILE_TEST_IS_REGULAR) || access(path,R_OK)) {
            fail(error,"Choose a readable image file.");
            return NULL;
        }
    }
    if (g_mkdir_with_parents(p->logs,0700)) {
        fail(error,g_strerror(errno)); return NULL;
    }
    g_autofree char *log = g_build_filename(p->logs,"photoshop-XXXXXX",NULL);
    int fd = g_mkstemp(log);
    if (fd<0) { fail(error,g_strerror(errno)); return NULL; }
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_take_stderr_fd(launcher,fd);
    g_subprocess_launcher_setenv(launcher,"WINEPREFIX",p->prefix,TRUE);
    g_subprocess_launcher_setenv(launcher,"WINEDEBUG","-all,err+all,warn+seh",TRUE);
    g_subprocess_launcher_setenv(launcher,"WINEDLLOVERRIDES","winemenubuilder.exe=",TRUE);
    g_autofree char *dir = g_path_get_dirname(p->exe);
    g_subprocess_launcher_set_cwd(launcher,dir);
    g_autofree char *winfile = NULL;
    if (path) {
        winfile = g_strconcat("Z:",path,NULL);
        g_strdelimit(winfile,"/",'\\');
    }
    g_autofree char *original = g_build_filename(g_get_home_dir(),"Applications","Photoshop2020","wineprefix",NULL);
    return g_subprocess_launcher_spawn(launcher,error,"/usr/bin/bwrap","--unshare-net",
        "--bind","/","/","--proc","/proc","--dev-bind","/dev","/dev",
        "--ro-bind-try",original,original,
        "--bind",p->prefix,p->prefix,"--","/usr/bin/wine",p->exe,winfile,NULL);
}
