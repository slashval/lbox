#ifndef     _POSIX_C_SOURCE
#define     _POSIX_C_SOURCE     200809L
#endif

#include    "pkg.h"
#include    <ctype.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>

#ifdef      _WIN32
#include    <windows.h>
#include    <direct.h>
#else
#include    <dirent.h>
#include    <sys/stat.h>
#endif

static void write_u32_le(u8 *p, u32 v) {

    p[0] = (u8)( v        & 0xFFu);
    p[1] = (u8)((v >>  8) & 0xFFu);
    p[2] = (u8)((v >> 16) & 0xFFu);
    p[3] = (u8)((v >> 24) & 0xFFu);

}

static u32 read_u32_le(const u8 *p) {

    return ((u32)p[0])       |
           ((u32)p[1] <<  8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);

}

static void str_copy_safe(char *dst, int dst_size, const char *src) {

    int     i;

    if (!dst || dst_size <= 0) { return; }

    if (!src) {

        dst[0] = '\0';

        return;

    }

    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) { dst[i] = src[i]; }

    dst[i] = '\0';

}

static int str_icmp_local(const char *a, const char *b) {

    while (*a && *b) {

        int     ca = tolower((unsigned char)*a);
        int     cb = tolower((unsigned char)*b);

        if (ca != cb) { return ca - cb; }

        ++a;
        ++b;

    }

    return tolower((unsigned char)*a) - tolower((unsigned char)*b);

}

static int has_ext_lpk(const char *name) {

    size_t  len;

    if (!name) { return 0; }

    len = strlen(name);

    if (len < 4) { return 0; }

    return str_icmp_local(name + len - 4, ".lpk") == 0;

}

static int is_dir_path(const char *path) {

#ifdef _WIN32

    DWORD   attr = GetFileAttributesA(path);

    return (attr != INVALID_FILE_ATTRIBUTES) &&
           ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0);

#else

    struct stat     st;

    if (stat(path, &st) != 0) { return 0; }

    return S_ISDIR(st.st_mode);

#endif

}

static int make_dir_single(const char *path) {

#ifdef _WIN32

    if (_mkdir(path) == 0) { return 1; }

    return is_dir_path(path);

#else

    if (mkdir(path, 0755) == 0) { return 1; }

    return is_dir_path(path);

#endif

}

static void trim_span(char *s) {

    size_t  len;
    size_t  start;

    if (!s) { return; }

    len   = strlen(s);
    start = 0;

    while (start < len && isspace((unsigned char)s[start])) { ++start; }

    while (len > start && isspace((unsigned char)s[len - 1])) { --len; }

    if (start > 0) { memmove(s, s + start, len - start); }

    s[len - start] = '\0';

}

static u32 parse_hex_color(const char *s, u32 fallback) {

    unsigned int    val;

    if (!s) { return fallback; }

    while (*s && isspace((unsigned char)*s)) { ++s; }

    if (*s == '#') { ++s; }

    if (sscanf(s, "%x", &val) == 1) { return (u32)val & 0x00FFFFFFu; }

    return fallback;

}

static u8 *read_file_bytes(const char *path, u32 *out_size) {

    FILE   *fp;
    long    fsize;
    u8     *buf;

    if (!path || !out_size) { return NULL; }

    fp = fopen(path, "rb");

    if (!fp) { return NULL; }

    fseek(fp, 0, SEEK_END);
    fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fsize < 0 || fsize > 33554432L) {

        fclose(fp);

        return NULL;

    }

    buf = (u8 *)malloc((size_t)(fsize > 0 ? fsize : 1));

    if (!buf) {

        fclose(fp);

        return NULL;

    }

    if (fsize > 0 && fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {

        free(buf);
        fclose(fp);

        return NULL;

    }

    fclose(fp);
    *out_size = (u32)fsize;

    return buf;

}

static int write_file_bytes(const char *path, const u8 *data, u32 size) {

    FILE   *fp;

    if (!path) { return 0; }

    fp = fopen(path, "wb");

    if (!fp) { return 0; }

    if (size > 0 && data) {

        if (fwrite(data, 1, (size_t)size, fp) != (size_t)size) {

            fclose(fp);

            return 0;

        }

    }

    fclose(fp);

    return 1;

}

static void join_path(char *out, int out_size, const char *dir, const char *name) {

    size_t  len;
    int     need_sep;

    if (!out || out_size <= 0) { return; }

    if (!dir || dir[0] == '\0' || strcmp(dir, ".") == 0) {

        str_copy_safe(out, out_size, name);

        return;

    }

    len      = strlen(dir);
    need_sep = (dir[len - 1] != '/' && dir[len - 1] != '\\');

    if (need_sep) {

        if ((int)(len + 1 + strlen(name) + 1) <= out_size) {

            sprintf(out, "%s/%s", dir, name);

        } else {

            out[0] = '\0';

        }

    } else {

        if ((int)(len + strlen(name) + 1) <= out_size) {

            sprintf(out, "%s%s", dir, name);

        } else {

            out[0] = '\0';

        }

    }

}

static void extract_basename(char *out, int out_size, const char *path) {

    const char *p;
    const char *last;

    if (!path) {

        str_copy_safe(out, out_size, "");

        return;

    }

    last = path;

    for (p = path; *p; ++p) {

        if (*p == '/' || *p == '\\') { last = p + 1; }

    }

    str_copy_safe(out, out_size, last);

}

u32 pkg_crc32(const u8 *data, u32 size) {

    u32     crc;
    u32     i;
    int     b;

    crc = 0xFFFFFFFFu;

    for (i = 0; i < size; ++i) {

        crc ^= (u32)data[i];

        for (b = 0; b < 8; ++b) {

            if (crc & 1u) {

                crc = (crc >> 1) ^ 0xEDB88320u;

            } else {

                crc >>= 1;

            }

        }

    }

    return crc ^ 0xFFFFFFFFu;

}

u32 pkg_guess_type(const char *name) {

    size_t  len;

    if (!name) { return PKG_TYPE_RAW; }

    len = strlen(name);

    if (len >= 4 && str_icmp_local(name + len - 4, ".cfg") == 0) { return PKG_TYPE_CFG; }
    if (len >= 4 && str_icmp_local(name + len - 4, ".map") == 0) { return PKG_TYPE_MAP; }
    if (len >= 4 && str_icmp_local(name + len - 4, ".bmp") == 0) { return PKG_TYPE_BMP; }
    if (len >= 2 && str_icmp_local(name + len - 2, ".c")   == 0) { return PKG_TYPE_SRC; }
    if (len >= 2 && str_icmp_local(name + len - 2, ".h")   == 0) { return PKG_TYPE_SRC; }

    return PKG_TYPE_RAW;

}

void pkg_init(PkgArchive *pkg) {

    if (!pkg) { return; }

    pkg -> entry_count = 0;
    pkg -> entries     = NULL;

}

void pkg_free(PkgArchive *pkg) {

    int     i;

    if (!pkg) { return; }

    if (pkg -> entries) {

        for (i = 0; i < pkg -> entry_count; ++i) {

            if (pkg -> entries[i].data) {

                free(pkg -> entries[i].data);
                pkg -> entries[i].data = NULL;

            }

        }

        free(pkg -> entries);
        pkg -> entries = NULL;

    }

    pkg -> entry_count = 0;

}

int pkg_load_mem(PkgArchive *pkg, const u8 *data, u32 size) {

    u32     version;
    u32     entry_count;
    u32     toc_offset;
    u32     i;

    if (!pkg || !data || size < 24u) { return 0; }

    if (memcmp(data, PKG_MAGIC, 8) != 0) { return 0; }

    version     = read_u32_le(data + 8);
    entry_count = read_u32_le(data + 16);
    toc_offset  = read_u32_le(data + 20);

    if (version != PKG_VERSION || entry_count > PKG_MAX_ENTRIES) { return 0; }

    if (toc_offset > size || (size - toc_offset) < (entry_count * 64u)) {

        return 0;

    }

    pkg_free(pkg);
    pkg_init(pkg);

    for (i = 0; i < entry_count; ++i) {

        const u8   *rec;
        char        ename[PKG_NAME_MAX];
        u32         etype;
        u32         eoff;
        u32         esize;
        u32         ecrc;

        rec   = data + toc_offset + (i * 64u);
        memcpy(ename, rec, PKG_NAME_MAX);
        ename[PKG_NAME_MAX - 1] = '\0';

        etype = read_u32_le(rec + 48);
        eoff  = read_u32_le(rec + 52);
        esize = read_u32_le(rec + 56);
        ecrc  = read_u32_le(rec + 60);

        if (eoff > size || (size - eoff) < esize || esize > 16777216u) {

            pkg_free(pkg);

            return 0;

        }

        if (pkg_crc32(data + eoff, esize) != ecrc) {

            pkg_free(pkg);

            return 0;

        }

        if (!pkg_set(pkg, ename, etype, data + eoff, esize)) {

            pkg_free(pkg);

            return 0;

        }

    }

    return 1;

}

static int pkg_load_lpk(PkgArchive *pkg, const char *path) {

    u8     *buf;
    u32     size;
    int     ok;

    buf = read_file_bytes(path, &size);

    if (!buf) { return 0; }

    ok = pkg_load_mem(pkg, buf, size);
    free(buf);

    return ok;

}

static int pkg_load_dir(PkgArchive *pkg, const char *dir_path) {

#ifdef _WIN32

    WIN32_FIND_DATAA    fd;
    HANDLE              h;
    char                pattern[300];

    join_path(pattern, sizeof(pattern), dir_path, "*");
    h = FindFirstFileA(pattern, &fd);

    if (h == INVALID_HANDLE_VALUE) { return 0; }

    pkg_free(pkg);
    pkg_init(pkg);

    do {

        char    full[320];
        u8     *data;
        u32     size;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { continue; }
        if (fd.cFileName[0] == '.')                         { continue; }

        join_path(full, sizeof(full), dir_path, fd.cFileName);
        data = read_file_bytes(full, &size);

        if (data) {

            pkg_set(pkg, fd.cFileName, pkg_guess_type(fd.cFileName), data, size);
            free(data);

        }

    } while (FindNextFileA(h, &fd));

    FindClose(h);

    return pkg_find(pkg, "game.cfg") != NULL;

#else

    DIR            *d;
    struct dirent  *ent;

    d = opendir(dir_path);

    if (!d) { return 0; }

    pkg_free(pkg);
    pkg_init(pkg);

    while ((ent = readdir(d)) != NULL) {

        char        full[512];
        struct stat st;
        u8         *data;
        u32         size;

        if (ent -> d_name[0] == '.') { continue; }

        join_path(full, sizeof(full), dir_path, ent -> d_name);

        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) { continue; }

        data = read_file_bytes(full, &size);

        if (data) {

            pkg_set(pkg, ent -> d_name, pkg_guess_type(ent -> d_name), data, size);
            free(data);

        }

    }

    closedir(d);

    return pkg_find(pkg, "game.cfg") != NULL;

#endif

}

int pkg_load(PkgArchive *pkg, const char *path) {

    if (!pkg || !path) { return 0; }

    if (is_dir_path(path)) { return pkg_load_dir(pkg, path); }

    return pkg_load_lpk(pkg, path);

}

int pkg_save_mem(const PkgArchive *pkg, u8 **out_buf, u32 *out_size) {

    u32     toc_offset;
    u32     total_size;
    u32     cur_off;
    u8     *buf;
    int     i;

    if (!pkg || !out_buf || !out_size) { return 0; }

    cur_off = 24u;

    for (i = 0; i < pkg -> entry_count; ++i) { cur_off += pkg -> entries[i].size; }

    toc_offset = cur_off;
    total_size = toc_offset + ((u32)pkg -> entry_count * 64u);
    buf        = (u8 *)malloc((size_t)total_size);

    if (!buf) { return 0; }

    memcpy(buf, PKG_MAGIC, 8);
    write_u32_le(buf +  8, PKG_VERSION);
    write_u32_le(buf + 12, 0u);
    write_u32_le(buf + 16, (u32)pkg -> entry_count);
    write_u32_le(buf + 20, toc_offset);

    cur_off = 24u;

    for (i = 0; i < pkg -> entry_count; ++i) {

        const PkgEntry *e = &pkg -> entries[i];
        u8             *rec;

        if (e -> size > 0 && e -> data) {

            memcpy(buf + cur_off, e -> data, (size_t)e -> size);

        }

        rec = buf + toc_offset + ((u32)i * 64u);
        memset(rec, 0, 64);
        str_copy_safe((char *)rec, PKG_NAME_MAX, e -> name);
        write_u32_le(rec + 48, e -> type);
        write_u32_le(rec + 52, cur_off);
        write_u32_le(rec + 56, e -> size);
        write_u32_le(rec + 60, e -> crc32);

        cur_off += e -> size;

    }

    *out_buf  = buf;
    *out_size = total_size;

    return 1;

}

int pkg_save(const PkgArchive *pkg, const char *path) {

    u8     *buf;
    u32     size;
    int     ok;

    if (!pkg || !path) { return 0; }

    if (!pkg_save_mem(pkg, &buf, &size)) { return 0; }

    ok = write_file_bytes(path, buf, size);
    free(buf);

    return ok;

}

const PkgEntry *pkg_find(const PkgArchive *pkg, const char *name) {

    int     i;

    if (!pkg || !name) { return NULL; }

    for (i = 0; i < pkg -> entry_count; ++i) {

        if (str_icmp_local(pkg -> entries[i].name, name) == 0) {

            return &pkg -> entries[i];

        }

    }

    return NULL;

}

int pkg_set(PkgArchive *pkg,
            const char *name,
            u32 type,
            const void *data,
            u32 size) {

    int         i;
    u8         *copy;
    PkgEntry   *e;

    if (!pkg || !name || name[0] == '\0') { return 0; }

    if (size > 16777216u) { return 0; }

    copy = (u8 *)malloc((size_t)(size > 0 ? size : 1));

    if (!copy) { return 0; }

    if (size > 0 && data) { memcpy(copy, data, (size_t)size); }

    for (i = 0; i < pkg -> entry_count; ++i) {

        if (str_icmp_local(pkg -> entries[i].name, name) == 0) {

            e = &pkg -> entries[i];

            if (e -> data) { free(e -> data); }

            str_copy_safe(e -> name, PKG_NAME_MAX, name);
            e -> type  = type;
            e -> size  = size;
            e -> crc32 = pkg_crc32(copy, size);
            e -> data  = copy;

            return 1;

        }

    }

    if (pkg -> entry_count >= PKG_MAX_ENTRIES) {

        free(copy);

        return 0;

    }

    e = (PkgEntry *)realloc(pkg -> entries,
                            (size_t)(pkg -> entry_count + 1) * sizeof(PkgEntry));

    if (!e) {

        free(copy);

        return 0;

    }

    pkg -> entries = e;
    e              = &pkg -> entries[pkg -> entry_count];

    memset(e, 0, sizeof(*e));
    str_copy_safe(e -> name, PKG_NAME_MAX, name);

    e -> type  = type;
    e -> size  = size;
    e -> crc32 = pkg_crc32(copy, size);
    e -> data  = copy;

    ++pkg -> entry_count;

    return 1;

}

int pkg_set_file(PkgArchive *pkg, const char *name, const char *file_path) {

    u8     *data;
    u32     size;
    int     ok;

    if (!pkg || !name || !file_path) { return 0; }

    data = read_file_bytes(file_path, &size);

    if (!data) { return 0; }

    ok = pkg_set(pkg, name, pkg_guess_type(name), data, size);
    free(data);

    return ok;

}

int pkg_remove(PkgArchive *pkg, const char *name) {

    int     i;

    if (!pkg || !name) { return 0; }

    for (i = 0; i < pkg -> entry_count; ++i) {

        if (str_icmp_local(pkg -> entries[i].name, name) == 0) {

            if (pkg -> entries[i].data) { free(pkg -> entries[i].data); }

            if (i + 1 < pkg -> entry_count) {

                memmove(&pkg -> entries[i],
                        &pkg -> entries[i + 1],
                        (size_t)(pkg -> entry_count - 1 - i) * sizeof(PkgEntry));

            }

            --pkg -> entry_count;

            return 1;

        }

    }

    return 0;

}

void pkg_cfg_defaults(GameConfig *cfg) {

    if (!cfg) { return; }

    memset(cfg, 0, sizeof(*cfg));

    str_copy_safe(cfg -> title,       sizeof(cfg -> title),       "Untitled LBOX Game");
    str_copy_safe(cfg -> author,      sizeof(cfg -> author),      "Unknown");
    str_copy_safe(cfg -> version,     sizeof(cfg -> version),     "1.0");
    str_copy_safe(cfg -> description, sizeof(cfg -> description), "Custom LBOX 3D game");
    str_copy_safe(cfg -> map_entry,   sizeof(cfg -> map_entry),   "world.map");
    str_copy_safe(cfg -> wall_tex_1,  sizeof(cfg -> wall_tex_1),  "brick:128");
    str_copy_safe(cfg -> wall_tex_2,  sizeof(cfg -> wall_tex_2),  "metal:128:#56687a");
    str_copy_safe(cfg -> wall_tex_3,  sizeof(cfg -> wall_tex_3),  "stone:128:#78746e");
    str_copy_safe(cfg -> floor_tex,   sizeof(cfg -> floor_tex),   "checker:128:#30343a:#22262c");
    str_copy_safe(cfg -> ceil_tex,    sizeof(cfg -> ceil_tex),    "checker:128:#242830:#1a1e24");

    cfg -> has_ceiling     = 1;
    cfg -> has_skybox      = 0;
    cfg -> render_modern   = 1;
    cfg -> lightmap_res    = 16;
    cfg -> fog_color       = PACK_RGB(14, 16, 24);
    cfg -> sky_color       = PACK_RGB(14, 16, 24);
    cfg -> sky_top         = PACK_RGB(28, 56, 108);
    cfg -> sky_horizon     = PACK_RGB(110, 146, 192);
    cfg -> sun_color       = PACK_RGB(255, 240, 212);
    cfg -> ambient_color   = PACK_RGB(56, 62, 74);
    cfg -> sun_dir.x       = 0.38f;
    cfg -> sun_dir.y       = 0.86f;
    cfg -> sun_dir.z       = 0.34f;
    cfg -> bloom_intensity = 0.55f;
    cfg -> fog_start       = 6.0f;
    cfg -> fog_end         = 34.0f;
    cfg -> cell_size       = 2.0f;
    cfg -> wall_height     = 2.8f;
    cfg -> fov             = 72.0f;
    cfg -> move_speed      = 6.2f;
    cfg -> sprint_speed    = 9.4f;
    cfg -> jump_vel        = 6.8f;
    cfg -> gravity         = 18.5f;
    cfg -> air_accel       = 12.0f;
    cfg -> air_cap         = 1.05f;
    cfg -> ground_accel    = 11.0f;
    cfg -> friction        = 6.5f;
    cfg -> player_radius   = 0.36f;
    cfg -> player_height   = 1.75f;
    cfg -> eye_height      = 1.48f;
    cfg -> step_height     = 0.48f;
    cfg -> mouse_sens      = 0.0028f;
    cfg -> mouse_smooth    = 0.28f;
    cfg -> spawn_yaw       = 0.0f;
    cfg -> beep_jump_freq  = 220.0f;
    cfg -> beep_jump_ms    = 55;
    cfg -> beep_land_freq  = 150.0f;
    cfg -> beep_land_ms    = 65;
    cfg -> beep_pick_freq  = 580.0f;
    cfg -> beep_pick_ms    = 80;

}

static void apply_cfg_pair(GameConfig *cfg, const char *key, const char *val) {

    if (strcmp(key, "title") == 0) {

        str_copy_safe(cfg -> title, sizeof(cfg -> title), val);

    } else if (strcmp(key, "author") == 0) {

        str_copy_safe(cfg -> author, sizeof(cfg -> author), val);

    } else if (strcmp(key, "version") == 0) {

        str_copy_safe(cfg -> version, sizeof(cfg -> version), val);

    } else if (strcmp(key, "description") == 0) {

        str_copy_safe(cfg -> description, sizeof(cfg -> description), val);

    } else if (strcmp(key, "map") == 0) {

        str_copy_safe(cfg -> map_entry, sizeof(cfg -> map_entry), val);

    } else if (strcmp(key, "wall_tex_1") == 0) {

        str_copy_safe(cfg -> wall_tex_1, sizeof(cfg -> wall_tex_1), val);

    } else if (strcmp(key, "wall_tex_2") == 0) {

        str_copy_safe(cfg -> wall_tex_2, sizeof(cfg -> wall_tex_2), val);

    } else if (strcmp(key, "wall_tex_3") == 0) {

        str_copy_safe(cfg -> wall_tex_3, sizeof(cfg -> wall_tex_3), val);

    } else if (strcmp(key, "floor_tex") == 0) {

        str_copy_safe(cfg -> floor_tex, sizeof(cfg -> floor_tex), val);

    } else if (strcmp(key, "ceil_tex") == 0) {

        str_copy_safe(cfg -> ceil_tex, sizeof(cfg -> ceil_tex), val);

    } else if (strcmp(key, "has_ceiling") == 0) {

        cfg -> has_ceiling = atoi(val) ? 1 : 0;

    } else if (strcmp(key, "has_skybox") == 0) {

        cfg -> has_skybox = atoi(val) ? 1 : 0;

    } else if (strcmp(key, "render_modern") == 0) {

        cfg -> render_modern = atoi(val) ? 1 : 0;

    } else if (strcmp(key, "lightmap_res") == 0) {

        cfg -> lightmap_res = atoi(val);

    } else if (strcmp(key, "fog_color") == 0) {

        cfg -> fog_color = parse_hex_color(val, cfg -> fog_color);

    } else if (strcmp(key, "sky_color") == 0) {

        cfg -> sky_color = parse_hex_color(val, cfg -> sky_color);

    } else if (strcmp(key, "sky_top") == 0) {

        cfg -> sky_top = parse_hex_color(val, cfg -> sky_top);

    } else if (strcmp(key, "sky_horizon") == 0) {

        cfg -> sky_horizon = parse_hex_color(val, cfg -> sky_horizon);

    } else if (strcmp(key, "sun_color") == 0) {

        cfg -> sun_color = parse_hex_color(val, cfg -> sun_color);

    } else if (strcmp(key, "ambient_color") == 0) {

        cfg -> ambient_color = parse_hex_color(val, cfg -> ambient_color);

    } else if (strcmp(key, "sun_dir") == 0) {

        float   sx;
        float   sy;
        float   sz;

        if (sscanf(val, "%f %f %f", &sx, &sy, &sz) == 3) {

            float   len = (sx * sx) + (sy * sy) + (sz * sz);

            if (len > 0.000001f) {

                float   s = 1.0f;
                int     k;

                for (k = 0; k < 8; ++k) { s = 0.5f * (s + (len / s)); }

                cfg -> sun_dir.x = sx / s;
                cfg -> sun_dir.y = sy / s;
                cfg -> sun_dir.z = sz / s;

            }

        }

    } else if (strcmp(key, "bloom_intensity") == 0) {

        cfg -> bloom_intensity = (float)atof(val);

    } else if (strcmp(key, "fog_start") == 0) {

        cfg -> fog_start = (float)atof(val);

    } else if (strcmp(key, "fog_end") == 0) {

        cfg -> fog_end = (float)atof(val);

    } else if (strcmp(key, "cell_size") == 0) {

        cfg -> cell_size = (float)atof(val);

    } else if (strcmp(key, "wall_height") == 0) {

        cfg -> wall_height = (float)atof(val);

    } else if (strcmp(key, "fov") == 0) {

        cfg -> fov = (float)atof(val);

    } else if (strcmp(key, "move_speed") == 0) {

        cfg -> move_speed = (float)atof(val);

    } else if (strcmp(key, "sprint_speed") == 0) {

        cfg -> sprint_speed = (float)atof(val);

    } else if (strcmp(key, "jump_vel") == 0) {

        cfg -> jump_vel = (float)atof(val);

    } else if (strcmp(key, "gravity") == 0) {

        cfg -> gravity = (float)atof(val);

    } else if (strcmp(key, "air_accel") == 0) {

        cfg -> air_accel = (float)atof(val);

    } else if (strcmp(key, "air_cap") == 0) {

        cfg -> air_cap = (float)atof(val);

    } else if (strcmp(key, "ground_accel") == 0) {

        cfg -> ground_accel = (float)atof(val);

    } else if (strcmp(key, "friction") == 0) {

        cfg -> friction = (float)atof(val);

    } else if (strcmp(key, "player_radius") == 0) {

        cfg -> player_radius = (float)atof(val);

    } else if (strcmp(key, "player_height") == 0) {

        cfg -> player_height = (float)atof(val);

    } else if (strcmp(key, "eye_height") == 0) {

        cfg -> eye_height = (float)atof(val);

    } else if (strcmp(key, "step_height") == 0) {

        cfg -> step_height = (float)atof(val);

    } else if (strcmp(key, "mouse_sens") == 0) {

        cfg -> mouse_sens = (float)atof(val);

    } else if (strcmp(key, "mouse_smooth") == 0) {

        cfg -> mouse_smooth = (float)atof(val);

    } else if (strcmp(key, "spawn_yaw") == 0) {

        cfg -> spawn_yaw = (float)atof(val);

    } else if (strcmp(key, "beep_jump_freq") == 0) {

        cfg -> beep_jump_freq = (float)atof(val);

    } else if (strcmp(key, "beep_jump_ms") == 0) {

        cfg -> beep_jump_ms = atoi(val);

    } else if (strcmp(key, "beep_land_freq") == 0) {

        cfg -> beep_land_freq = (float)atof(val);

    } else if (strcmp(key, "beep_land_ms") == 0) {

        cfg -> beep_land_ms = atoi(val);

    } else if (strcmp(key, "beep_pick_freq") == 0) {

        cfg -> beep_pick_freq = (float)atof(val);

    } else if (strcmp(key, "beep_pick_ms") == 0) {

        cfg -> beep_pick_ms = atoi(val);

    }

}

int pkg_cfg_parse(GameConfig *cfg, const u8 *data, u32 size) {

    u32     pos;
    char    line[512];

    if (!cfg) { return 0; }

    pkg_cfg_defaults(cfg);

    if (!data || size == 0) { return 0; }

    pos = 0;

    while (pos < size) {

        int     len;
        char   *eq;
        char   *k;
        char   *v;

        len = 0;

        while (pos < size && data[pos] != '\n' && data[pos] != '\r') {

            if (len + 1 < (int)sizeof(line)) { line[len++] = (char)data[pos]; }

            ++pos;

        }

        while (pos < size && (data[pos] == '\n' || data[pos] == '\r')) { ++pos; }

        line[len] = '\0';
        trim_span(line);

        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') { continue; }

        eq = strchr(line, '=');

        if (!eq) { continue; }

        *eq = '\0';
        k   = line;
        v   = eq + 1;

        trim_span(k);
        trim_span(v);
        apply_cfg_pair(cfg, k, v);

    }

    if (cfg -> cell_size < 0.5f)    { cfg -> cell_size    = 0.5f; }
    if (cfg -> wall_height < 0.5f)  { cfg -> wall_height  = 0.5f; }
    if (cfg -> lightmap_res < 4)    { cfg -> lightmap_res = 4; }
    if (cfg -> lightmap_res > 16)   { cfg -> lightmap_res = 16; }
    if (cfg -> fov < 30.0f)         { cfg -> fov          = 30.0f; }
    if (cfg -> fov > 120.0f)        { cfg -> fov          = 120.0f; }

    return 1;

}

int pkg_cfg_format(const GameConfig *cfg, char *buf, int buf_size) {

    int     n;

    if (!cfg || !buf || buf_size < 2048) { return 0; }

    n = sprintf(buf,
                "title = %s\n"
                "author = %s\n"
                "version = %s\n"
                "description = %s\n"
                "map = %s\n"
                "wall_tex_1 = %s\n"
                "wall_tex_2 = %s\n"
                "wall_tex_3 = %s\n"
                "floor_tex = %s\n"
                "ceil_tex = %s\n",
                cfg -> title,
                cfg -> author,
                cfg -> version,
                cfg -> description,
                cfg -> map_entry,
                cfg -> wall_tex_1,
                cfg -> wall_tex_2,
                cfg -> wall_tex_3,
                cfg -> floor_tex,
                cfg -> ceil_tex);

    n += sprintf(buf + n,
                 "has_ceiling = %d\n"
                 "has_skybox = %d\n"
                 "render_modern = %d\n"
                 "lightmap_res = %d\n"
                 "fog_color = #%06x\n"
                 "sky_color = #%06x\n"
                 "sky_top = #%06x\n"
                 "sky_horizon = #%06x\n"
                 "sun_color = #%06x\n"
                 "ambient_color = #%06x\n"
                 "sun_dir = %.2f %.2f %.2f\n",
                 cfg -> has_ceiling,
                 cfg -> has_skybox,
                 cfg -> render_modern,
                 cfg -> lightmap_res,
                 (unsigned int)(cfg -> fog_color     & 0x00FFFFFFu),
                 (unsigned int)(cfg -> sky_color     & 0x00FFFFFFu),
                 (unsigned int)(cfg -> sky_top       & 0x00FFFFFFu),
                 (unsigned int)(cfg -> sky_horizon   & 0x00FFFFFFu),
                 (unsigned int)(cfg -> sun_color     & 0x00FFFFFFu),
                 (unsigned int)(cfg -> ambient_color & 0x00FFFFFFu),
                 (double)cfg -> sun_dir.x,
                 (double)cfg -> sun_dir.y,
                 (double)cfg -> sun_dir.z);

    n += sprintf(buf + n,
                 "bloom_intensity = %.2f\n"
                 "fog_start = %.2f\n"
                 "fog_end = %.2f\n"
                 "cell_size = %.2f\n"
                 "wall_height = %.2f\n"
                 "fov = %.1f\n"
                 "move_speed = %.2f\n"
                 "sprint_speed = %.2f\n"
                 "jump_vel = %.2f\n"
                 "gravity = %.2f\n"
                 "air_accel = %.2f\n"
                 "air_cap = %.2f\n"
                 "ground_accel = %.2f\n"
                 "friction = %.2f\n"
                 "player_radius = %.2f\n"
                 "player_height = %.2f\n"
                 "eye_height = %.2f\n"
                 "step_height = %.2f\n",
                 (double)cfg -> bloom_intensity,
                 (double)cfg -> fog_start,
                 (double)cfg -> fog_end,
                 (double)cfg -> cell_size,
                 (double)cfg -> wall_height,
                 (double)cfg -> fov,
                 (double)cfg -> move_speed,
                 (double)cfg -> sprint_speed,
                 (double)cfg -> jump_vel,
                 (double)cfg -> gravity,
                 (double)cfg -> air_accel,
                 (double)cfg -> air_cap,
                 (double)cfg -> ground_accel,
                 (double)cfg -> friction,
                 (double)cfg -> player_radius,
                 (double)cfg -> player_height,
                 (double)cfg -> eye_height,
                 (double)cfg -> step_height);

    n += sprintf(buf + n,
                 "mouse_sens = %.4f\n"
                 "mouse_smooth = %.2f\n"
                 "spawn_yaw = %.1f\n"
                 "beep_jump_freq = %.1f\n"
                 "beep_jump_ms = %d\n"
                 "beep_land_freq = %.1f\n"
                 "beep_land_ms = %d\n"
                 "beep_pick_freq = %.1f\n"
                 "beep_pick_ms = %d\n",
                 (double)cfg -> mouse_sens,
                 (double)cfg -> mouse_smooth,
                 (double)cfg -> spawn_yaw,
                 (double)cfg -> beep_jump_freq,
                 cfg -> beep_jump_ms,
                 (double)cfg -> beep_land_freq,
                 cfg -> beep_land_ms,
                 (double)cfg -> beep_pick_freq,
                 cfg -> beep_pick_ms);

    return n > 0;

}

int pkg_cfg_set_key(PkgArchive *pkg, const char *key, const char *value) {

    const PkgEntry *ent;
    char           *out;
    int             out_cap;
    int             out_len;
    u32             pos;
    int             replaced;

    if (!pkg || !key || !value) { return 0; }

    ent      = pkg_find(pkg, "game.cfg");
    out_cap  = (ent ? (int)ent -> size : 0) + 512;
    out      = (char *)malloc((size_t)out_cap);

    if (!out) { return 0; }

    out_len  = 0;
    replaced = 0;

    if (ent && ent -> data) {

        pos = 0;

        while (pos < ent -> size) {

            char    raw[512];
            char    tmp[512];
            char   *eq;
            int     rlen;

            rlen = 0;

            while (pos < ent -> size &&
                   ent -> data[pos] != '\n' &&
                   ent -> data[pos] != '\r') {

                if (rlen + 1 < (int)sizeof(raw)) {

                    raw[rlen++] = (char)ent -> data[pos];

                }

                ++pos;

            }

            while (pos < ent -> size &&
                   (ent -> data[pos] == '\n' || ent -> data[pos] == '\r')) {

                ++pos;

            }

            raw[rlen] = '\0';
            str_copy_safe(tmp, sizeof(tmp), raw);
            trim_span(tmp);

            eq = strchr(tmp, '=');

            if (eq && tmp[0] != '#' && tmp[0] != ';') {

                *eq = '\0';
                trim_span(tmp);

                if (strcmp(tmp, key) == 0) {

                    out_len  += sprintf(out + out_len, "%s = %s\n", key, value);
                    replaced  = 1;

                    continue;

                }

            }

            out_len += sprintf(out + out_len, "%s\n", raw);

        }

    }

    if (!replaced) { out_len += sprintf(out + out_len, "%s = %s\n", key, value); }

    replaced = pkg_set(pkg, "game.cfg", PKG_TYPE_CFG, out, (u32)out_len);
    free(out);

    return replaced;

}

int pkg_cfg_get_key(const PkgArchive *pkg,
                    const char *key,
                    char *out,
                    int out_size) {

    const PkgEntry *ent;
    u32             pos;

    if (!pkg || !key || !out || out_size <= 0) { return 0; }

    ent = pkg_find(pkg, "game.cfg");

    if (!ent || !ent -> data) { return 0; }

    pos = 0;

    while (pos < ent -> size) {

        char    line[512];
        char   *eq;
        int     len;

        len = 0;

        while (pos < ent -> size &&
               ent -> data[pos] != '\n' &&
               ent -> data[pos] != '\r') {

            if (len + 1 < (int)sizeof(line)) { line[len++] = (char)ent -> data[pos]; }

            ++pos;

        }

        while (pos < ent -> size &&
               (ent -> data[pos] == '\n' || ent -> data[pos] == '\r')) {

            ++pos;

        }

        line[len] = '\0';
        trim_span(line);

        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') { continue; }

        eq = strchr(line, '=');

        if (!eq) { continue; }

        *eq = '\0';
        trim_span(line);

        if (strcmp(line, key) == 0) {

            char   *val = eq + 1;

            trim_span(val);
            str_copy_safe(out, out_size, val);

            return 1;

        }

    }

    return 0;

}

int pkg_pack_dir(const char *dir_path, const char *lpk_path) {

    PkgArchive  pkg;
    int         ok;

    if (!dir_path || !lpk_path) { return 0; }

    pkg_init(&pkg);

    if (!pkg_load_dir(&pkg, dir_path)) {

        pkg_free(&pkg);

        return 0;

    }

    ok = pkg_save(&pkg, lpk_path);
    pkg_free(&pkg);

    return ok;

}

int pkg_unpack_dir(const char *lpk_path, const char *dir_path) {

    PkgArchive  pkg;
    int         i;
    int         ok;

    if (!lpk_path || !dir_path) { return 0; }

    if (!make_dir_single(dir_path)) { return 0; }

    pkg_init(&pkg);

    if (!pkg_load_lpk(&pkg, lpk_path)) {

        pkg_free(&pkg);

        return 0;

    }

    ok = 1;

    for (i = 0; i < pkg.entry_count; ++i) {

        char    out_path[512];

        join_path(out_path, sizeof(out_path), dir_path, pkg.entries[i].name);

        if (!write_file_bytes(out_path, pkg.entries[i].data, pkg.entries[i].size)) {

            ok = 0;

        }

    }

    pkg_free(&pkg);

    return ok;

}

int pkg_create_template(const char *target_path, const char *title) {

    static const char *map_lines[13] = {

        "tex 0 stone:128:#72706b\n",
        "tex 1 brick:128\n",
        "tex 2 metal:128:#506478\n",
        "tex 3 checker:128:#363c46:#262b34\n",
        "box 0.0 -0.5 0.0 20.0 0.0 20.0 3 0.5 0.5\n",
        "box 0.0 0.0 0.0 20.0 5.0 0.8 1 0.5 0.5\n",
        "box 0.0 0.0 19.2 20.0 5.0 20.0 1 0.5 0.5\n",
        "box 0.0 0.0 0.8 0.8 5.0 19.2 1 0.5 0.5\n",
        "box 19.2 0.0 0.8 20.0 5.0 19.2 1 0.5 0.5\n",
        "box 0.0 5.0 0.0 20.0 5.6 20.0 2 0.5 0.5\n",
        "ramp 5.0 0.0 6.0 9.0 2.0 13.0 +z 0 0.5 0.5\n",
        "box 5.0 1.6 13.0 15.0 2.0 17.0 2 0.5 0.5\n",
        "pillar 14.0 0.0 6.0 1.0 5.0 8 0\n"

    };

    static const char *map_tail =
        "light 10.0 4.2 10.0 1.0 0.9 0.75 16.0 1.1 0\n"
        "spawn 3.0 0.0 3.0 35.0\n"
        "entity crystal 7.0 2.0 15.0\n"
        "entity goal 14.0 2.0 15.0\n";

    GameConfig  cfg;
    PkgArchive  pkg;
    char        cfg_buf[3072];
    char        map_buf[1536];
    int         map_len;
    int         i;
    int         ok;

    if (!target_path) { return 0; }

    pkg_cfg_defaults(&cfg);

    if (title && title[0] != '\0') {

        str_copy_safe(cfg.title, sizeof(cfg.title), title);

    }

    str_copy_safe(cfg.description,
                  sizeof(cfg.description),
                  "Starter LBOX 3D multi-level template");

    if (!pkg_cfg_format(&cfg, cfg_buf, sizeof(cfg_buf))) { return 0; }

    map_len = 0;

    for (i = 0; i < 13; ++i) {

        map_len += sprintf(map_buf + map_len, "%s", map_lines[i]);

    }

    map_len += sprintf(map_buf + map_len, "%s", map_tail);

    if (has_ext_lpk(target_path)) {

        pkg_init(&pkg);
        pkg_set(&pkg, "game.cfg",  PKG_TYPE_CFG, cfg_buf, (u32)strlen(cfg_buf));
        pkg_set(&pkg, "world.map", PKG_TYPE_MAP, map_buf, (u32)map_len);
        ok = pkg_save(&pkg, target_path);
        pkg_free(&pkg);

        return ok;

    } else {

        char    cfg_path[512];
        char    map_path[512];

        if (!make_dir_single(target_path)) { return 0; }

        join_path(cfg_path, sizeof(cfg_path), target_path, "game.cfg");
        join_path(map_path, sizeof(map_path), target_path, "world.map");

        ok  = write_file_bytes(cfg_path, (const u8 *)cfg_buf, (u32)strlen(cfg_buf));
        ok &= write_file_bytes(map_path, (const u8 *)map_buf, (u32)map_len);

        return ok;

    }

}

static void stamp_preview_box(PkgInfo *info,
                              float min_x,
                              float min_z,
                              float max_x,
                              float max_z,
                              float x0,
                              float z0,
                              float x1,
                              float z1,
                              u8 tile) {

    float   span_x;
    float   span_z;
    int     px0;
    int     pz0;
    int     px1;
    int     pz1;
    int     pz;
    int     px;

    span_x = max_x - min_x;
    span_z = max_z - min_z;

    if (span_x < 1.0f) { span_x = 1.0f; }
    if (span_z < 1.0f) { span_z = 1.0f; }

    px0 = (int)(((x0 - min_x) / span_x) * 23.0f);
    px1 = (int)(((x1 - min_x) / span_x) * 23.0f);
    pz0 = (int)(((z0 - min_z) / span_z) * 23.0f);
    pz1 = (int)(((z1 - min_z) / span_z) * 23.0f);

    if (px0 < 0) { px0 = 0; }
    if (pz0 < 0) { pz0 = 0; }
    if (px1 > 23) { px1 = 23; }
    if (pz1 > 23) { pz1 = 23; }

    for (pz = pz0; pz <= pz1; ++pz) {

        for (px = px0; px <= px1; ++px) {

            info -> preview[(pz * PKG_MAX_MAP_DIM) + px] = tile;

        }

    }

}

static void parse_3d_map_preview(PkgInfo *info, const u8 *data, u32 size) {

    u32     pos;
    float   min_x;
    float   min_z;
    float   max_x;
    float   max_z;
    int     have_bounds;
    int     pass;

    min_x       = 0.0f;
    min_z       = 0.0f;
    max_x       = 20.0f;
    max_z       = 20.0f;
    have_bounds = 0;

    for (pass = 0; pass < 2; ++pass) {

        pos = 0;

        while (pos < size) {

            char    line[256];
            int     len;
            float   x0;
            float   y0;
            float   z0;
            float   x1;
            float   y1;
            float   z1;
            char    kw[32];

            len = 0;

            while (pos < size && data[pos] != '\n' && data[pos] != '\r') {

                if (len + 1 < (int)sizeof(line)) { line[len++] = (char)data[pos]; }

                ++pos;

            }

            while (pos < size && (data[pos] == '\n' || data[pos] == '\r')) { ++pos; }

            line[len] = '\0';
            trim_span(line);

            if (line[0] == '\0' || line[0] == '#' || line[0] == ';') { continue; }

            if (sscanf(line, "%31s", kw) != 1) { continue; }

            if (strcmp(kw, "box") == 0 ||
                strcmp(kw, "ramp") == 0 ||
                strcmp(kw, "stairs") == 0) {

                if (sscanf(line, "%*s %f %f %f %f %f %f",
                           &x0, &y0, &z0, &x1, &y1, &z1) == 6) {

                    if (pass == 0) {

                        if (!have_bounds) {

                            min_x = x0; max_x = x1;
                            min_z = z0; max_z = z1;
                            have_bounds = 1;

                        } else {

                            if (x0 < min_x) { min_x = x0; }
                            if (x1 > max_x) { max_x = x1; }
                            if (z0 < min_z) { min_z = z0; }
                            if (z1 > max_z) { max_z = z1; }

                        }

                    } else {

                        u8  t = (strcmp(kw, "ramp") == 0 || strcmp(kw, "stairs") == 0) ? 2 : 1;

                        if (y1 - y0 < 1.2f && y0 < 0.1f && (x1 - x0) > (max_x - min_x) * 0.6f) {

                            continue;

                        }

                        if (y0 > 2.5f && (x1 - x0) > (max_x - min_x) * 0.6f) { continue; }

                        stamp_preview_box(info, min_x, min_z, max_x, max_z,
                                          x0, z0, x1, z1, t);

                    }

                }

            } else if (strcmp(kw, "pillar") == 0) {

                float   cx;
                float   cy;
                float   cz;
                float   r;

                if (sscanf(line, "%*s %f %f %f %f", &cx, &cy, &cz, &r) == 4 && pass == 1) {

                    stamp_preview_box(info, min_x, min_z, max_x, max_z,
                                      cx - r, cz - r, cx + r, cz + r, 3);

                }

            } else if (strcmp(kw, "spawn") == 0 && pass == 1) {

                if (sscanf(line, "%*s %f %f %f", &x0, &y0, &z0) == 3) {

                    stamp_preview_box(info, min_x, min_z, max_x, max_z,
                                      x0 - 0.5f, z0 - 0.5f, x0 + 0.5f, z0 + 0.5f, 4);

                }

            } else if (strcmp(kw, "entity") == 0 && pass == 1) {

                char    et[32];

                if (sscanf(line, "%*s %31s %f %f %f", et, &x0, &y0, &z0) == 4) {

                    u8  t = (strcmp(et, "crystal") == 0) ? 5 :
                            (strcmp(et, "goal")    == 0) ? 6 : 3;

                    stamp_preview_box(info, min_x, min_z, max_x, max_z,
                                      x0 - 0.4f, z0 - 0.4f, x0 + 0.4f, z0 + 0.4f, t);

                }

            }

        }

    }

    info -> map_w = 24;
    info -> map_h = 24;

}

static void parse_map_preview(PkgInfo *info, const u8 *data, u32 size) {

    u32     pos;
    int     gx;
    int     gz;
    int     max_w;

    info -> map_w = 0;
    info -> map_h = 0;

    memset(info -> preview, 0, sizeof(info -> preview));

    if (!data || size == 0) { return; }

    pos = 0;

    while (pos < size && (isspace((unsigned char)data[pos]) || data[pos] == '#')) {

        if (data[pos] == '#') {

            while (pos < size && data[pos] != '\n') { ++pos; }

        } else {

            ++pos;

        }

    }

    if (pos < size && isalpha((unsigned char)data[pos]) &&
        data[pos] != 'P' && data[pos] != 'C' && data[pos] != 'G') {

        parse_3d_map_preview(info, data, size);

        return;

    }

    pos   = 0;
    gz    = 0;
    max_w = 0;

    while (pos < size && gz < PKG_MAX_MAP_DIM) {

        int     had_token;

        gx        = 0;
        had_token = 0;

        while (pos < size && data[pos] != '\n' && data[pos] != '\r') {

            char    ch = (char)data[pos];

            if (!isspace((unsigned char)ch)) {

                u8  tile = 0;

                if (ch == '1' || ch == '#')      { tile = 1; }
                else if (ch == '2' || ch == '%') { tile = 2; }
                else if (ch == '3' || ch == '@') { tile = 3; }
                else if (ch == 'P' || ch == 'p') { tile = 4; }
                else if (ch == 'C' || ch == 'c') { tile = 5; }
                else if (ch == 'G' || ch == 'g') { tile = 6; }

                if (gx < PKG_MAX_MAP_DIM) {

                    info -> preview[(gz * PKG_MAX_MAP_DIM) + gx] = tile;
                    ++gx;

                }

                had_token = 1;

            }

            ++pos;

        }

        while (pos < size && (data[pos] == '\n' || data[pos] == '\r')) { ++pos; }

        if (had_token) {

            if (gx > max_w) { max_w = gx; }

            ++gz;

        }

    }

    info -> map_w = max_w;
    info -> map_h = gz;

}

int pkg_probe(const char *path, PkgInfo *info) {

    PkgArchive      pkg;
    const PkgEntry *cfg_ent;
    const PkgEntry *map_ent;

    if (!path || !info) { return 0; }

    memset(info, 0, sizeof(*info));
    str_copy_safe(info -> path, sizeof(info -> path), path);
    extract_basename(info -> filename, sizeof(info -> filename), path);
    info -> is_dir = is_dir_path(path);

    pkg_init(&pkg);

    if (!pkg_load(&pkg, path)) {

        pkg_free(&pkg);

        return 0;

    }

    info -> entry_count = pkg.entry_count;
    cfg_ent             = pkg_find(&pkg, "game.cfg");

    if (cfg_ent) {

        pkg_cfg_parse(&info -> cfg, cfg_ent -> data, cfg_ent -> size);

    } else {

        pkg_cfg_defaults(&info -> cfg);

    }

    map_ent = pkg_find(&pkg, info -> cfg.map_entry);

    if (map_ent) {

        parse_map_preview(info, map_ent -> data, map_ent -> size);

    }

    pkg_free(&pkg);

    return 1;

}

static int cmp_pkg_info(const void *a, const void *b) {

    const PkgInfo  *pa = (const PkgInfo *)a;
    const PkgInfo  *pb = (const PkgInfo *)b;

    return str_icmp_local(pa -> filename, pb -> filename);

}

int pkg_scan_dir(const char *dir_path, PkgInfo *out, int max_count) {

    int     found;

    if (!dir_path || !out || max_count <= 0) { return 0; }

    found = 0;

#ifdef _WIN32

    {

        WIN32_FIND_DATAA    fd;
        HANDLE              h;
        char                pattern[300];

        join_path(pattern, sizeof(pattern), dir_path, "*");
        h = FindFirstFileA(pattern, &fd);

        if (h == INVALID_HANDLE_VALUE) { return 0; }

        do {

            char    full[320];

            if (found >= max_count)        { break; }
            if (fd.cFileName[0] == '.')    { continue; }

            join_path(full, sizeof(full), dir_path, fd.cFileName);

            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {

                char    cfg[360];
                FILE   *fp;

                join_path(cfg, sizeof(cfg), full, "game.cfg");
                fp = fopen(cfg, "rb");

                if (fp) {

                    fclose(fp);

                    if (pkg_probe(full, &out[found])) { ++found; }

                }

            } else if (has_ext_lpk(fd.cFileName)) {

                if (pkg_probe(full, &out[found])) { ++found; }

            }

        } while (FindNextFileA(h, &fd));

        FindClose(h);

    }

#else

    {

        DIR            *d;
        struct dirent  *ent;

        d = opendir(dir_path);

        if (!d) { return 0; }

        while ((ent = readdir(d)) != NULL && found < max_count) {

            char        full[512];
            struct stat st;

            if (ent -> d_name[0] == '.') { continue; }

            join_path(full, sizeof(full), dir_path, ent -> d_name);

            if (stat(full, &st) != 0) { continue; }

            if (S_ISDIR(st.st_mode)) {

                char    cfg[600];
                FILE   *fp;

                join_path(cfg, sizeof(cfg), full, "game.cfg");
                fp = fopen(cfg, "rb");

                if (fp) {

                    fclose(fp);

                    if (pkg_probe(full, &out[found])) { ++found; }

                }

            } else if (S_ISREG(st.st_mode) && has_ext_lpk(ent -> d_name)) {

                if (pkg_probe(full, &out[found])) { ++found; }

            }

        }

        closedir(d);

    }

#endif

    if (found > 1) { qsort(out, (size_t)found, sizeof(PkgInfo), cmp_pkg_info); }

    return found;

}

int pkg_scan_default(PkgInfo *out, int max_count) {

    static const char *dirs[3] = { "packages", "games", "." };
    int     total;
    int     d;

    if (!out || max_count <= 0) { return 0; }

    total = 0;

    for (d = 0; d < 3 && total < max_count; ++d) {

        PkgInfo     tmp[32];
        int         n;
        int         i;

        n = pkg_scan_dir(dirs[d], tmp, 32);

        for (i = 0; i < n && total < max_count; ++i) {

            int     dup;
            int     j;

            if (strcmp(dirs[d], ".") == 0 && tmp[i].is_dir) { continue; }

            dup = 0;

            for (j = 0; j < total; ++j) {

                if (str_icmp_local(out[j].filename, tmp[i].filename) == 0) {

                    dup = 1;
                    break;

                }

            }

            if (!dup) { out[total++] = tmp[i]; }

        }

    }

    if (total > 1) { qsort(out, (size_t)total, sizeof(PkgInfo), cmp_pkg_info); }

    return total;

}
