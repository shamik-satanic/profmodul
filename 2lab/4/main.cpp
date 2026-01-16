#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#define PATH_SEPARATOR '\\'
#else
#include <dirent.h>
#include <unistd.h>
#define PATH_SEPARATOR '/'
#endif

#define MAX_PATH_LEN 1024
#define MAX_FILES 10000

typedef struct {
    char path[MAX_PATH_LEN];
    int processed;
} FileEntry;

FileEntry processed_files[MAX_FILES];
int processed_count = 0;

int is_already_processed(const char *path) {
    for (int i = 0; i < processed_count; i++) {
        if (strcmp(processed_files[i].path, path) == 0) {
            return 1;
        }
    }
    return 0;
}

void mark_as_processed(const char *path) {
    if (processed_count < MAX_FILES && !is_already_processed(path)) {
        strncpy(processed_files[processed_count].path, path, MAX_PATH_LEN - 1);
        processed_files[processed_count].processed = 1;
        processed_count++;
    }
}

void get_filename(const char *path, char *filename, size_t size) {
    const char *last_sep = strrchr(path, PATH_SEPARATOR);
    if (last_sep != NULL) {
        strncpy(filename, last_sep + 1, size - 1);
    } else {
        strncpy(filename, path, size - 1);
    }
    filename[size - 1] = '\0';
}

void get_extension(const char *filename, char *ext, size_t size) {
    const char *dot = strrchr(filename, '.');
    if (dot != NULL && dot != filename) {
        strncpy(ext, dot + 1, size - 1);
    } else {
        strcpy(ext, "(none)");
    }
    ext[size - 1] = '\0';
}

#ifdef _WIN32
unsigned long long get_disk_address(const char *filepath) {
    HANDLE hFile = CreateFile(filepath, GENERIC_READ, FILE_SHARE_READ,
                             NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    if (hFile == INVALID_HANDLE_VALUE) {
        return 0;
    }

    STARTING_VCN_INPUT_BUFFER startVcn = {0};
    RETRIEVAL_POINTERS_BUFFER rpBuf;
    DWORD bytesReturned;

    BOOL result = DeviceIoControl(hFile, FSCTL_GET_RETRIEVAL_POINTERS,
                                 &startVcn, sizeof(startVcn),
                                 &rpBuf, sizeof(rpBuf),
                                 &bytesReturned, NULL);

    CloseHandle(hFile);

    if (result && rpBuf.ExtentCount > 0) {
        return (unsigned long long)rpBuf.Extents[0].Lcn.QuadPart;
    }

    return 0;
}

void list_directory_windows(const char *dir_path, int current_depth,
                           int recmin, int recmax) {
    if (current_depth > recmax) {
        return;
    }

    char search_path[MAX_PATH_LEN];
    snprintf(search_path, sizeof(search_path), "%s\\*", dir_path);

    WIN32_FIND_DATA find_data;
    HANDLE hFind = FindFirstFile(search_path, &find_data);

    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }

    do {
        if (strcmp(find_data.cFileName, ".") == 0 ||
            strcmp(find_data.cFileName, "..") == 0) {
            continue;
        }

        char full_path[MAX_PATH_LEN];
        snprintf(full_path, sizeof(full_path), "%s\\%s", dir_path, find_data.cFileName);

        if (is_already_processed(full_path)) {
            continue;
        }

        if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            list_directory_windows(full_path, current_depth + 1, recmin, recmax);
        } else {
            if (current_depth >= recmin && current_depth <= recmax) {
                char filename[256];
                char extension[64];

                get_filename(full_path, filename, sizeof(filename));
                get_extension(filename, extension, sizeof(extension));

                unsigned long long disk_addr = get_disk_address(full_path);

                printf("%-40s | %-10s | 0x%016llX | %s\n",
                       filename, extension, disk_addr, full_path);

                mark_as_processed(full_path);
            }
        }
    } while (FindNextFile(hFind, &find_data));

    FindClose(hFind);
}

#else
unsigned long long get_disk_address(const char *filepath) {
    struct stat st;
    if (stat(filepath, &st) == 0) {
        return (unsigned long long)st.st_ino;
    }
    return 0;
}

void list_directory_unix(const char *dir_path, int current_depth,
                        int recmin, int recmax) {
    if (current_depth > recmax) {
        return;
    }

    DIR *dir = opendir(dir_path);
    if (dir == NULL) {
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char full_path[MAX_PATH_LEN];
        snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, entry->d_name);

        if (is_already_processed(full_path)) {
            continue;
        }

        struct stat st;
        if (stat(full_path, &st) == -1) {
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            list_directory_unix(full_path, current_depth + 1, recmin, recmax);
        } else if (S_ISREG(st.st_mode)) {
            if (current_depth >= recmin && current_depth <= recmax) {
                char filename[256];
                char extension[64];

                get_filename(full_path, filename, sizeof(filename));
                get_extension(filename, extension, sizeof(extension));

                unsigned long long disk_addr = get_disk_address(full_path);

                printf("%-40s | %-10s | 0x%016llX | %s\n",
                       filename, extension, disk_addr, full_path);

                mark_as_processed(full_path);
            }
        }
    }

    closedir(dir);
}

#endif

void list_directory(const char *dir_path, int recmin, int recmax) {
#ifdef _WIN32
    list_directory_windows(dir_path, 0, recmin, recmax);
#else
    list_directory_unix(dir_path, 0, recmin, recmax);
#endif
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <recmin> <recmax> <directory1> [directory2] ...\n\n", argv[0]);
        fprintf(stderr, "Parameters:\n");
        fprintf(stderr, "  recmin    - Minimum recursion depth (0 = current directory)\n");
        fprintf(stderr, "  recmax    - Maximum recursion depth\n");
        fprintf(stderr, "  directory - Path(s) to directory to list\n\n");
        fprintf(stderr, "Examples:\n");
        fprintf(stderr, "  %s 0 0 .              # List files in current directory only\n", argv[0]);
        fprintf(stderr, "  %s 0 2 .              # List files up to 2 levels deep\n", argv[0]);
        fprintf(stderr, "  %s 1 1 C:\\\\Users       # List only files in immediate subdirectories\n", argv[0]);
        fprintf(stderr, "  %s 0 1 . C:\\\\temp     # List files in multiple directories\n", argv[0]);
        return 1;
    }

    int recmin = atoi(argv[1]);
    int recmax = atoi(argv[2]);

    if (recmin < 0 || recmax < 0 || recmin > recmax) {
        fprintf(stderr, "Error: recmin and recmax must be non-negative, and recmin <= recmax\n");
        return 1;
    }

    printf("Recursion depth: [%d..%d]\n", recmin, recmax);
    printf("Directories to scan: %d\n\n", argc - 3);

    printf("%-40s | %-10s | %-18s | %s\n", "FILENAME", "EXTENSION", "DISK ADDRESS", "FULL PATH");
    printf("%.40s-+-%.10s-+-%.18s-+-%s\n",
           "----------------------------------------",
           "----------",
           "------------------",
           "--------------------");

    for (int i = 3; i < argc; i++) {
        const char *dir_path = argv[i];
        struct stat st;
        if (stat(dir_path, &st) == -1) {
            fprintf(stderr, "\nWarning: Cannot access '%s'\n", dir_path);
            continue;
        }

        if (!S_ISDIR(st.st_mode)) {
            fprintf(stderr, "\nWarning: '%s' is not a directory\n", dir_path);
            continue;
        }

        list_directory(dir_path, recmin, recmax);
    }

    printf("\n========================================\n");
    printf("Total files listed: %d\n", processed_count);
    printf("========================================\n");

    return 0;
}