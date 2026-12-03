#include    "pkg.h"
#include    <ctype.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>

#ifndef     LBOX_SDL_CFLAGS
#define     LBOX_SDL_CFLAGS     "-I/usr/include/SDL -D_GNU_SOURCE=1 -D_REENTRANT"
#endif

#ifndef     LBOX_SDL_LIBS
#define     LBOX_SDL_LIBS       "-lSDL -lm"
#endif

static const char *entry_type_name(u32 type) {

    switch (type) {

        case PKG_TYPE_CFG: return "CFG";
        case PKG_TYPE_MAP: return "MAP";
        case PKG_TYPE_BMP: return "BMP";
        case PKG_TYPE_SRC: return "SRC";
        default:           return "RAW";

    }

}

static int file_exists(const char *path) {

    FILE   *fp;

    if (!path) { return 0; }

    fp = fopen(path, "rb");

    if (!fp) { return 0; }

    fclose(fp);

    return 1;

}

static void print_usage(void) {

    printf("LBOX Package Manager & Compiler (lbox-pkg)\n\n");
    printf("Usage:\n");
    printf("  lbox-pkg new     <dir|out.lpk> [title]\n");
    printf("  lbox-pkg pack    <dir> <out.lpk>\n");
    printf("  lbox-pkg unpack  <in.lpk> <dir>\n");
    printf("  lbox-pkg build   <dir|in.lpk> [-o <exe>] [--dev] [--win32] [--keep-c]\n");
    printf("  lbox-pkg list    <file.lpk|dir>\n");
    printf("  lbox-pkg set     <file.lpk> <entry> <local_file>\n");
    printf("  lbox-pkg get     <file.lpk> <entry> <out_file>\n");
    printf("  lbox-pkg rm      <file.lpk> <entry>\n");
    printf("  lbox-pkg cfg     <file.lpk> <key> [value]\n");
    printf("  lbox-pkg scan    [dir]\n");

}

static void default_exe_name(char *out, int out_size, const char *input, int win32) {

    char        clean[256];
    const char *p;
    const char *base;
    int         clen;
    int         len;
    int         i;

    for (clen = 0; clen + 1 < (int)sizeof(clean) && input[clen] != '\0'; ++clen) {

        clean[clen] = input[clen];

    }

    while (clen > 0 && (clean[clen - 1] == '/' || clean[clen - 1] == '\\')) {

        --clen;

    }

    clean[clen] = '\0';
    base        = clean;

    for (p = clean; *p; ++p) {

        if (*p == '/' || *p == '\\') { base = p + 1; }

    }

    len = (int)strlen(base);

    if (len >= 4 &&
        tolower((unsigned char)base[len - 4]) == '.' &&
        tolower((unsigned char)base[len - 3]) == 'l' &&
        tolower((unsigned char)base[len - 2]) == 'p' &&
        tolower((unsigned char)base[len - 1]) == 'k') {

        len -= 4;

    }

    if (len <= 0) {

        sprintf(out, win32 ? "lbox_game.exe" : "lbox_game");

        return;

    }

    for (i = 0; i < len && i + 6 < out_size; ++i) { out[i] = base[i]; }

    out[i] = '\0';

    if (win32) { strcat(out, ".exe"); }

}

static void copy_str_safe(char *dst, int dst_size, const char *src) {

    int     i;

    if (!dst || dst_size <= 0) { return; }

    if (!src) {

        dst[0] = '\0';

        return;

    }

    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) { dst[i] = src[i]; }

    dst[i] = '\0';

}

static int find_sdk_paths(int dev_mode,
                          char *inc_dir,
                          int inc_size,
                          char *lib_path,
                          int lib_size) {

    const char *home;
    const char *lib_name;

    lib_name = dev_mode ? "liblbox_dev.a" : "liblbox.a";
    home     = getenv("LBOX_HOME");

    {

        char    try_lib[128];

        sprintf(try_lib, "build/%s", lib_name);

        if (file_exists("src/lbox.h") && file_exists(try_lib)) {

            copy_str_safe(inc_dir, inc_size, "src");
            copy_str_safe(lib_path, lib_size, try_lib);

            return 1;

        }

        if (file_exists("src/lbox.h") && file_exists(lib_name)) {

            copy_str_safe(inc_dir, inc_size, "src");
            copy_str_safe(lib_path, lib_size, lib_name);

            return 1;

        }

    }

    if (home && home[0] != '\0') {

        char    try_inc[512];
        char    try_hdr[512];
        char    try_lib[512];

        sprintf(try_inc, "%s/src", home);
        sprintf(try_hdr, "%s/src/lbox.h", home);
        sprintf(try_lib, "%s/build/%s", home, lib_name);

        if (file_exists(try_hdr) && file_exists(try_lib)) {

            copy_str_safe(inc_dir, inc_size, try_inc);
            copy_str_safe(lib_path, lib_size, try_lib);

            return 1;

        }

    }

    return 0;

}

static int write_bundle_source(const char *c_path,
                               const u8 *lpk_data,
                               u32 lpk_size,
                               int has_game_c) {

    FILE   *fp;
    u32     i;

    fp = fopen(c_path, "w");

    if (!fp) { return 0; }

    fprintf(fp, "#include \"lbox.h\"\n\n");
    fprintf(fp, "static const u8 g_lbox_pkg_data[] = {\n");

    for (i = 0; i < lpk_size; ++i) {

        if ((i % 16u) == 0u) { fprintf(fp, "    "); }

        fprintf(fp, "0x%02x", (unsigned int)lpk_data[i]);

        if (i + 1u < lpk_size) { fprintf(fp, ","); }

        if ((i % 16u) == 15u || i + 1u == lpk_size) {

            fprintf(fp, "\n");

        } else {

            fprintf(fp, " ");

        }

    }

    fprintf(fp, "};\n\n");

    if (has_game_c) {

        fprintf(fp, "extern const LboxGameHooks *lbox_game_hooks(void);\n\n");

    }

    fprintf(fp, "int main(int argc, char *argv[]) {\n\n");
    fprintf(fp, "    Engine  eng;\n\n");
    fprintf(fp, "    (void)argc;\n");
    fprintf(fp, "    (void)argv;\n\n");
    fprintf(fp, "    if (!engine_init(&eng)) { return 1; }\n\n");

    if (has_game_c) {

        fprintf(fp,
                "    engine_run_embedded(&eng,\n"
                "                        g_lbox_pkg_data,\n"
                "                        (u32)sizeof(g_lbox_pkg_data),\n"
                "                        lbox_game_hooks());\n");

    } else {

        fprintf(fp,
                "    engine_run_embedded(&eng,\n"
                "                        g_lbox_pkg_data,\n"
                "                        (u32)sizeof(g_lbox_pkg_data),\n"
                "                        NULL);\n");

    }

    fprintf(fp, "    engine_shutdown(&eng);\n\n");
    fprintf(fp, "    return 0;\n\n");
    fprintf(fp, "}\n");

    fclose(fp);

    return 1;

}

static int cmd_build(int argc, char *argv[]) {

    const char     *input;
    const char     *out_arg;
    int             dev_mode;
    int             win32;
    int             keep_c;
    int             i;
    char            out_exe[256];
    char            bundle_c[320];
    char            game_c[320];
    char            inc_dir[512];
    char            lib_path[512];
    char            cmd[4096];
    PkgArchive      pkg;
    const PkgEntry *game_ent;
    u8             *lpk_bytes;
    u32             lpk_size;
    int             has_game_c;
    int             rc;

    input    = argv[2];
    out_arg  = NULL;
    dev_mode = 0;
    win32    = 0;
    keep_c   = 0;

    for (i = 3; i < argc; ++i) {

        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {

            out_arg = argv[++i];

        } else if (strcmp(argv[i], "--dev") == 0) {

            dev_mode = 1;

        } else if (strcmp(argv[i], "--win32") == 0) {

            win32 = 1;

        } else if (strcmp(argv[i], "--keep-c") == 0) {

            keep_c = 1;

        }

    }

    if (out_arg) {

        copy_str_safe(out_exe, sizeof(out_exe), out_arg);

    } else {

        default_exe_name(out_exe, sizeof(out_exe), input, win32);

    }

    if (!find_sdk_paths(dev_mode, inc_dir, sizeof(inc_dir), lib_path, sizeof(lib_path))) {

        fprintf(stderr,
                "Engine SDK library not found. Run 'make' first to build build/%s.\n",
                dev_mode ? "liblbox_dev.a" : "liblbox.a");

        return 1;

    }

    pkg_init(&pkg);

    if (!pkg_load(&pkg, input)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to load package or project: %s\n", input);

        return 1;

    }

    game_ent   = pkg_find(&pkg, "game.c");
    has_game_c = (game_ent != NULL && game_ent -> data != NULL && game_ent -> size > 0);
    sprintf(bundle_c, "%s.lbox_bundle.c", out_exe);
    sprintf(game_c,   "%s.lbox_game.c",   out_exe);

    if (has_game_c) {

        FILE   *gfp = fopen(game_c, "wb");

        if (!gfp) {

            pkg_free(&pkg);
            fprintf(stderr, "Failed to write temporary %s\n", game_c);

            return 1;

        }

        fwrite(game_ent -> data, 1, (size_t)game_ent -> size, gfp);
        fclose(gfp);

    }

    if (!pkg_save_mem(&pkg, &lpk_bytes, &lpk_size)) {

        pkg_free(&pkg);
        fprintf(stderr, "Out of memory packing %s\n", input);

        return 1;

    }

    if (!write_bundle_source(bundle_c, lpk_bytes, lpk_size, has_game_c)) {

        free(lpk_bytes);
        pkg_free(&pkg);
        fprintf(stderr, "Failed writing %s\n", bundle_c);

        return 1;

    }

    free(lpk_bytes);
    pkg_free(&pkg);

    if (win32) {

        sprintf(cmd,
                "i686-w64-mingw32-gcc -std=c89 -O2 -DLBOX_DEV=%d "
                "-I%s -Ithirdparty/SDL-1.2.15-win32/include/SDL "
                "%s %s %s -o %s "
                "-Lthirdparty/SDL-1.2.15-win32/lib -lmingw32 -lSDLmain -lSDL -lm -mwindows",
                dev_mode ? 1 : 0,
                inc_dir,
                bundle_c,
                has_game_c ? game_c : "",
                lib_path,
                out_exe);

    } else {

        sprintf(cmd,
                "gcc -std=c89 -Wall -Wextra -pedantic -Wno-long-long -O2 -DLBOX_DEV=%d "
                "-I%s %s %s %s %s -o %s %s",
                dev_mode ? 1 : 0,
                inc_dir,
                LBOX_SDL_CFLAGS,
                bundle_c,
                has_game_c ? game_c : "",
                lib_path,
                out_exe,
                LBOX_SDL_LIBS);

    }

    rc = system(cmd);

    if (!keep_c) {

        remove(bundle_c);
        if (has_game_c) { remove(game_c); }

    }

    if (rc != 0) {

        fprintf(stderr, "Compilation failed (exit code %d)\n", rc);

        return 1;

    }

    printf("Built standalone %s executable: %s (%u bytes embedded)\n",
           dev_mode ? "dev" : "release",
           out_exe,
           (unsigned int)lpk_size);

    return 0;

}

static int cmd_list(const char *path) {

    PkgArchive      pkg;
    PkgInfo         info;
    int             i;

    if (!pkg_probe(path, &info)) {

        fprintf(stderr, "Failed to read package: %s\n", path);

        return 1;

    }

    pkg_init(&pkg);

    if (!pkg_load(&pkg, path)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to load entries from: %s\n", path);

        return 1;

    }

    printf("Package : %s (%s)\n", info.filename, info.is_dir ? "DIR" : "LPK");
    printf("Title   : %s\n",      info.cfg.title);
    printf("Author  : %s\n",      info.cfg.author);
    printf("Version : %s\n",      info.cfg.version);
    printf("Entries : %d\n\n",    pkg.entry_count);

    printf("%-28s %-5s %10s %10s\n", "NAME", "TYPE", "SIZE", "CRC32");
    printf("%-28s %-5s %10s %10s\n", "----", "----", "----", "-----");

    for (i = 0; i < pkg.entry_count; ++i) {

        const PkgEntry *e = &pkg.entries[i];

        printf("%-28s %-5s %10u 0x%08X\n",
               e -> name,
               entry_type_name(e -> type),
               (unsigned int)e -> size,
               (unsigned int)e -> crc32);

    }

    pkg_free(&pkg);

    return 0;

}

static int cmd_get(const char *lpk_path, const char *entry, const char *out_path) {

    PkgArchive      pkg;
    const PkgEntry *e;
    FILE           *fp;

    pkg_init(&pkg);

    if (!pkg_load(&pkg, lpk_path)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to open package: %s\n", lpk_path);

        return 1;

    }

    e = pkg_find(&pkg, entry);

    if (!e) {

        pkg_free(&pkg);
        fprintf(stderr, "Entry not found: %s\n", entry);

        return 1;

    }

    fp = fopen(out_path, "wb");

    if (!fp) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to write file: %s\n", out_path);

        return 1;

    }

    if (e -> size > 0 && e -> data) { fwrite(e -> data, 1, (size_t)e -> size, fp); }

    fclose(fp);
    pkg_free(&pkg);

    printf("Extracted %s (%u bytes) -> %s\n",
           entry,
           (unsigned int)e -> size,
           out_path);

    return 0;

}

static int cmd_set(const char *lpk_path, const char *entry, const char *src_path) {

    PkgArchive  pkg;
    int         ok;

    pkg_init(&pkg);

    if (!pkg_load(&pkg, lpk_path)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to open package: %s\n", lpk_path);

        return 1;

    }

    if (!pkg_set_file(&pkg, entry, src_path)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to read file: %s\n", src_path);

        return 1;

    }

    ok = pkg_save(&pkg, lpk_path);
    pkg_free(&pkg);

    if (!ok) {

        fprintf(stderr, "Failed to save package: %s\n", lpk_path);

        return 1;

    }

    printf("Updated %s -> %s\n", entry, lpk_path);

    return 0;

}

static int cmd_rm(const char *lpk_path, const char *entry) {

    PkgArchive  pkg;
    int         ok;

    pkg_init(&pkg);

    if (!pkg_load(&pkg, lpk_path)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to open package: %s\n", lpk_path);

        return 1;

    }

    if (!pkg_remove(&pkg, entry)) {

        pkg_free(&pkg);
        fprintf(stderr, "Entry not found: %s\n", entry);

        return 1;

    }

    ok = pkg_save(&pkg, lpk_path);
    pkg_free(&pkg);

    if (!ok) {

        fprintf(stderr, "Failed to save package: %s\n", lpk_path);

        return 1;

    }

    printf("Removed %s from %s\n", entry, lpk_path);

    return 0;

}

static int cmd_cfg(const char *lpk_path, const char *key, const char *val) {

    PkgArchive  pkg;
    int         ok;

    pkg_init(&pkg);

    if (!pkg_load(&pkg, lpk_path)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to open package: %s\n", lpk_path);

        return 1;

    }

    if (!val) {

        char    buf[256];

        if (!pkg_cfg_get_key(&pkg, key, buf, sizeof(buf))) {

            pkg_free(&pkg);
            fprintf(stderr, "Key not found: %s\n", key);

            return 1;

        }

        printf("%s = %s\n", key, buf);
        pkg_free(&pkg);

        return 0;

    }

    if (!pkg_cfg_set_key(&pkg, key, val)) {

        pkg_free(&pkg);
        fprintf(stderr, "Failed to set key: %s\n", key);

        return 1;

    }

    ok = pkg_save(&pkg, lpk_path);
    pkg_free(&pkg);

    if (!ok) {

        fprintf(stderr, "Failed to save package: %s\n", lpk_path);

        return 1;

    }

    printf("Set %s = %s in %s\n", key, val, lpk_path);

    return 0;

}

static int cmd_scan(const char *dir) {

    PkgInfo     list[32];
    int         count;
    int         i;

    count = dir ? pkg_scan_dir(dir, list, 32) : pkg_scan_default(list, 32);

    printf("Detected %d package(s):\n", count);

    for (i = 0; i < count; ++i) {

        printf("  [%s] %-22s  \"%s\" (%d entries)\n",
               list[i].is_dir ? "DIR" : "LPK",
               list[i].path,
               list[i].cfg.title,
               list[i].entry_count);

    }

    return 0;

}

int main(int argc, char *argv[]) {

    const char *cmd;

    if (argc < 2) {

        print_usage();

        return 1;

    }

    cmd = argv[1];

    if (strcmp(cmd, "new") == 0 && argc >= 3) {

        const char *title = (argc >= 4) ? argv[3] : "New LBOX Game";

        if (!pkg_create_template(argv[2], title)) {

            fprintf(stderr, "Failed to create template: %s\n", argv[2]);

            return 1;

        }

        printf("Created package template: %s\n", argv[2]);

        return 0;

    }

    if (strcmp(cmd, "pack") == 0 && argc >= 4) {

        if (!pkg_pack_dir(argv[2], argv[3])) {

            fprintf(stderr, "Failed to pack %s -> %s\n", argv[2], argv[3]);

            return 1;

        }

        printf("Packed %s -> %s\n", argv[2], argv[3]);

        return 0;

    }

    if (strcmp(cmd, "unpack") == 0 && argc >= 4) {

        if (!pkg_unpack_dir(argv[2], argv[3])) {

            fprintf(stderr, "Failed to unpack %s -> %s\n", argv[2], argv[3]);

            return 1;

        }

        printf("Unpacked %s -> %s\n", argv[2], argv[3]);

        return 0;

    }

    if ((strcmp(cmd, "build") == 0 || strcmp(cmd, "compile") == 0) && argc >= 3) {

        return cmd_build(argc, argv);

    }

    if (strcmp(cmd, "list") == 0 && argc >= 3) { return cmd_list(argv[2]); }

    if (strcmp(cmd, "get") == 0 && argc >= 5) { return cmd_get(argv[2], argv[3], argv[4]); }

    if (strcmp(cmd, "set") == 0 && argc >= 5) { return cmd_set(argv[2], argv[3], argv[4]); }

    if (strcmp(cmd, "rm") == 0 && argc >= 4) { return cmd_rm(argv[2], argv[3]); }

    if (strcmp(cmd, "cfg") == 0 && argc >= 4) {

        return cmd_cfg(argv[2], argv[3], (argc >= 5) ? argv[4] : NULL);

    }

    if (strcmp(cmd, "scan") == 0) {

        return cmd_scan((argc >= 3) ? argv[2] : NULL);

    }

    print_usage();

    return 1;

}
