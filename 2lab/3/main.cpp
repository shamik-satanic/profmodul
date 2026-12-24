#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

#define MAX_PATH_LEN 512
#define MAX_SEARCH_LEN 256
#define MAX_FILES 100

int count_occurrences(const char *filepath, const char *search_str) {
    FILE *fp = fopen(filepath, "r");
    if (fp == NULL) {
        return -1;
    }

    int count = 0;
    char line[1024];
    size_t search_len = strlen(search_str);

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *pos = line;
        while ((pos = strstr(pos, search_str)) != NULL) {
            count++;
            pos += search_len;
        }
    }

    fclose(fp);
    return count;
}

#ifdef _WIN32

typedef struct {
    char filepath[MAX_PATH_LEN];
    char search_str[MAX_SEARCH_LEN];
    int result;
} SearchTask;

DWORD WINAPI search_thread(LPVOID param) {
    SearchTask *task = (SearchTask *)param;
    task->result = count_occurrences(task->filepath, task->search_str);
    return 0;
}

int search_in_files_windows(char files[][MAX_PATH_LEN], int file_count, const char *search_str) {
    HANDLE threads[MAX_FILES];
    SearchTask tasks[MAX_FILES];
    int total_found = 0;

    printf("Starting search in %d files...\n\n", file_count);

    for (int i = 0; i < file_count; i++) {
        strcpy(tasks[i].filepath, files[i]);
        strcpy(tasks[i].search_str, search_str);
        tasks[i].result = 0;

        threads[i] = CreateThread(NULL, 0, search_thread, &tasks[i], 0, NULL);
        if (threads[i] == NULL) {
            fprintf(stderr, "Failed to create thread for file: %s\n", files[i]);
        }
    }

    WaitForMultipleObjects(file_count, threads, TRUE, INFINITE);

    printf("=== SEARCH RESULTS ===\n");
    for (int i = 0; i < file_count; i++) {
        if (tasks[i].result > 0) {
            printf("File: %s\n", tasks[i].filepath);
            printf("  Occurrences: %d\n\n", tasks[i].result);
            total_found += tasks[i].result;
        } else if (tasks[i].result == -1) {
            fprintf(stderr, "Error reading file: %s\n", tasks[i].filepath);
        }
        CloseHandle(threads[i]);
    }

    return total_found;
}

void fork_bomb_windows(int n, int depth, int max_depth) {
    if (depth >= max_depth || n <= 0) {
        return;
    }

    printf("[Process at depth %d] PID: %d\n", depth, GetCurrentProcessId());
    Sleep(100);

    int children = (n > 2) ? 2 : n;
    int per_child = n / 2;

    for (int i = 0; i < children && per_child > 0; i++) {
        STARTUPINFO si = {sizeof(si)};
        PROCESS_INFORMATION pi;

        char cmd[512];
        snprintf(cmd, sizeof(cmd), "cmd /c echo [Child] Depth: %d, PID: %d",
                 depth + 1, GetCurrentProcessId());

        if (CreateProcess(NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE,
                          NULL, NULL, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 1000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }

        per_child--;
    }
}

#else

int search_in_files_unix(char files[][MAX_PATH_LEN], int file_count, const char *search_str) {
    pid_t pids[MAX_FILES];
    int total_found = 0;

    printf("Starting search in %d files...\n\n", file_count);

    for (int i = 0; i < file_count; i++) {
        pids[i] = fork();

        if (pids[i] < 0) {
            perror("Fork failed");
            exit(1);
        } else if (pids[i] == 0) {
            int count = count_occurrences(files[i], search_str);
            exit(count >= 0 ? count : 255);
        }
    }

    printf("=== SEARCH RESULTS ===\n");
    for (int i = 0; i < file_count; i++) {
        int status;
        waitpid(pids[i], &status, 0);

        if (WIFEXITED(status)) {
            int count = WEXITSTATUS(status);
            if (count > 0 && count < 255) {
                printf("File: %s\n", files[i]);
                printf("  Occurrences: %d\n\n", count);
                total_found += count;
            } else if (count == 255) {
                fprintf(stderr, "Error reading file: %s\n", files[i]);
            }
        }
    }

    return total_found;
}

void fork_bomb_unix(int n, int depth, int max_depth) {
    if (depth >= max_depth || n <= 0) {
        return;
    }

    printf("[Process at depth %d] PID: %d\n", depth, getpid());

    if (n == 1) {
        return;
    }

    int left_count = n / 2;
    int right_count = n - left_count - 1;

    if (left_count > 0) {
        pid_t pid = fork();
        if (pid == 0) {
            fork_bomb_unix(left_count, depth + 1, max_depth);
            exit(0);
        }
    }
    if (right_count > 0) {
        pid_t pid = fork();
        if (pid == 0) {
            fork_bomb_unix(right_count, depth + 1, max_depth);
            exit(0);
        }
    }

    while (wait(NULL) > 0);
}

#endif

int calculate_tree_height(int n) {
    if (n <= 0) return 0;
    int height = 0;
    int nodes = 1;
    while (nodes < n) {
        height++;
        nodes = nodes * 2 + 1;
    }
    return height + 1;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <file_list.txt> <search_string>\n", argv[0]);
        fprintf(stderr, "Example: %s files.txt \"hello world\"\n", argv[0]);
        fprintf(stderr, "\nfile_list.txt should contain one file path per line.\n");
        return 1;
    }

    const char *file_list_path = argv[1];
    const char *search_str = argv[2];

    printf("File list: %s\n", file_list_path);
    printf("Search string: \"%s\"\n", search_str);
    printf("String length: %zu\n\n", strlen(search_str));

    FILE *fp = fopen(file_list_path, "r");
    if (fp == NULL) {
        perror("Error opening file list");
        return 1;
    }

    char files[MAX_FILES][MAX_PATH_LEN];
    int file_count = 0;

    while (fgets(files[file_count], MAX_PATH_LEN, fp) != NULL && file_count < MAX_FILES) {
        files[file_count][strcspn(files[file_count], "\r\n")] = 0;
        if (strlen(files[file_count]) > 0) {
            printf("File %d: %s\n", file_count + 1, files[file_count]);
            file_count++;
        }
    }
    fclose(fp);

    if (file_count == 0) {
        fprintf(stderr, "No files found in list!\n");
        return 1;
    }

    printf("\n");

#ifdef _WIN32
    int total_found = search_in_files_windows(files, file_count, search_str);
#else
    int total_found = search_in_files_unix(files, file_count, search_str);
#endif

    if (total_found > 0) {
        printf("=== SUMMARY ===\n");
        printf("Total occurrences found: %d\n", total_found);
        printf("Search completed successfully!\n");
    } else {
        printf("=== NO RESULTS ===\n");
        printf("String \"%s\" not found in any files!\n\n", search_str);

        int str_len = strlen(search_str);
        if (str_len > 0) {
            printf("Launching controlled fork bomb with %d processes...\n", str_len);
            int max_depth = calculate_tree_height(str_len);
            printf("Tree height: %d\n\n", max_depth);

#ifdef _WIN32
            fork_bomb_windows(str_len, 0, max_depth);
#else
            fork_bomb_unix(str_len, 0, max_depth);
#endif

            printf("\nFork bomb completed.\n");
        }
    }

    return 0;
}