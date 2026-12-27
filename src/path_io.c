#include "path_io.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <wchar.h>

static wchar_t *wide_path(const char *path) {
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (!size) {
        errno = EILSEQ;
        return NULL;
    }
    wchar_t *wide = calloc((size_t)size, sizeof *wide);
    if (!wide) return NULL;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, size)) {
        free(wide);
        errno = EILSEQ;
        return NULL;
    }
    return wide;
}

FILE *path_open(const char *path, PathMode mode) {
    static const wchar_t *const modes[] = {L"r", L"w", L"wx"};
    wchar_t *wide = wide_path(path);
    if (!wide) return NULL;
    FILE *file = _wfopen(wide, modes[mode]);
    int saved = errno;
    free(wide);
    errno = saved;
    return file;
}

/* An absent output is safe. Reject aliases and indeterminate identities. */
bool path_conflicts(const char *existing, const char *output) {
    wchar_t *a = wide_path(existing), *b = wide_path(output);
    bool conflict = true;
    if (a && b) {
        DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        HANDLE y = CreateFileW(b, 0, share, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (y == INVALID_HANDLE_VALUE) {
            DWORD error = GetLastError();
            conflict = error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
        } else {
            HANDLE x = CreateFileW(a, 0, share, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
            if (x != INVALID_HANDLE_VALUE) {
                BY_HANDLE_FILE_INFORMATION i, j;
                if (GetFileInformationByHandle(x, &i) && GetFileInformationByHandle(y, &j)) {
                    conflict = i.dwVolumeSerialNumber == j.dwVolumeSerialNumber &&
                               i.nFileIndexHigh == j.nFileIndexHigh && i.nFileIndexLow == j.nFileIndexLow;
                }
                CloseHandle(x);
            }
            CloseHandle(y);
        }
    }
    free(a);
    free(b);
    return conflict;
}

bool path_replace(const char *temporary, const char *output) {
    wchar_t *a = wide_path(temporary), *b = wide_path(output);
    bool ok = a && b && MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING);
    free(a);
    free(b);
    return ok;
}

int path_remove(const char *path) {
    wchar_t *wide = wide_path(path);
    if (!wide) return -1;
    int rc = _wremove(wide);
    int saved = errno;
    free(wide);
    errno = saved;
    return rc;
}

void path_print(FILE *stream, const char *path) {
    /* Preserve UTF-8 in pipes, and bypass the active code page on a console. */
    HANDLE handle = GetStdHandle(stream == stderr ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    DWORD mode, written;
    if (GetConsoleMode(handle, &mode)) {
        wchar_t *wide = wide_path(path);
        if (wide) {
            fflush(stream);
            BOOL ok = WriteConsoleW(handle, wide, (DWORD)wcslen(wide), &written, NULL);
            free(wide);
            if (ok) return;
        }
    }
    fputs(path, stream);
}

#else
#include <sys/stat.h>

FILE *path_open(const char *path, PathMode mode) {
    static const char *const modes[] = {"r", "w", "wx"};
    return fopen(path, modes[mode]);
}

bool path_conflicts(const char *existing, const char *output) {
    struct stat a, b;
    if (stat(output, &b) != 0) return errno != ENOENT;
    if (stat(existing, &a) != 0) return true;
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

bool path_replace(const char *temporary, const char *output) {
    return rename(temporary, output) == 0;
}

int path_remove(const char *path) { return remove(path); }
void path_print(FILE *stream, const char *path) { fputs(path, stream); }
#endif

void path_error(const char *path) {
    int saved = errno;
    path_print(stderr, path);
    fprintf(stderr, ": %s\n", strerror(saved));
}
