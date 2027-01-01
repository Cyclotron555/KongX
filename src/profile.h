#pragma once
#include <gio/gio.h>

#define APP_NAME "KongX"
#define PS_EXE "drive_c/Program Files/Adobe/Adobe Photoshop 2020/Photoshop.exe"

typedef struct {
    char *root, *prefix, *exe, *logs, *version;
    gboolean ready, fallback;
} Profile;
void profile_init(Profile *p);
void profile_clear(Profile *p);
gboolean profile_setup(Profile *p, GError **error);
GSubprocess *profile_launch(Profile *p, const char *file, GError **error);
