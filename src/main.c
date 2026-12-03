#include    "lbox.h"
#include    <stdio.h>
#include    <string.h>

static void print_cli_help(const char *prog) {

    printf("LBOX Runtime (%s build)\n", LBOX_DEV ? "dev" : "release");
    printf("Usage: %s [--pkg <path.lpk|dir>] [--help]\n", prog);
    printf("Opens the package launcher to test .lpk or project games.\n");
    printf("Use lbox-pkg build to compile a standalone game executable.\n");

}

int main(int argc, char *argv[]) {

    Engine      eng;
    const char *pkg_path;
    int         i;

    pkg_path = NULL;

    for (i = 1; i < argc; ++i) {

        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {

            print_cli_help(argv[0]);

            return 0;

        } else if (strcmp(argv[i], "--pkg") == 0 && i + 1 < argc) {

            pkg_path = argv[++i];

        } else if (argv[i][0] != '-') {

            pkg_path = argv[i];

        }

    }

    if (!engine_init(&eng)) { return 1; }

    engine_run(&eng, pkg_path);
    engine_shutdown(&eng);

    return 0;

}
