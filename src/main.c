#include "cli.h"
#ifdef _WIN32
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

/* Use the Unicode CRT entry point before any lossy ANSI conversion can occur. */
int wmain(int argc, wchar_t **wide) {
    char **argv = calloc((size_t)argc + 1, sizeof *argv);
    if (!argv) return 1;
    int status = 1;
    for (int i = 0; i < argc; ++i) {
        int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, NULL, 0, NULL, NULL);
        if (size) argv[i] = malloc((size_t)size);
        if (!argv[i] || !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1,
                                            argv[i], size, NULL, NULL)) {
            fputs("Cannot convert command line to UTF-8.\n", stderr);
            goto done;
        }
    }
    status = run_cli(argc, argv);
done:
    for (int i = 0; i < argc; ++i) free(argv[i]);
    free(argv);
    return status;
}
#else
int main(int argc,char **argv){return run_cli(argc,argv);}
#endif
