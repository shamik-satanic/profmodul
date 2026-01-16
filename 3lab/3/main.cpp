#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

#define MAX_RESULTS 1000
#define REQUIRED_MATCHES 50

int gcd(int a, int b) {
    while (b != 0) {
        int temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

int euler_phi(int n) {
    int result = 0;
    for (int i = 1; i < n; i++) {
        if (gcd(i, n) == 1) {
            result++;
        }
    }
    return result;
}

void get_reduced_residue_system(int n, int *system, int *size) {
    *size = 0;
    for (int i = 1; i < n; i++) {
        if (gcd(i, n) == 1) {
            system[(*size)++] = i;
        }
    }
}

int is_prime(int n) {
    if (n <= 1) return 0;
    if (n <= 3) return 1;
    if (n % 2 == 0 || n % 3 == 0) return 0;

    for (int i = 5; i * i <= n; i += 6) {
        if (n % i == 0 || n % (i + 2) == 0)
            return 0;
    }
    return 1;
}

#ifdef _WIN32

typedef struct {
    HANDLE parent_to_child_read;
    HANDLE parent_to_child_write;
    HANDLE child_to_parent_read;
    HANDLE child_to_parent_write;
} PipeHandles;

DWORD WINAPI child_process(LPVOID param) {
    PipeHandles *pipes = (PipeHandles *)param;

    printf("\n[CHILD] Child process started (Thread ID: %lu)\n", GetCurrentThreadId());

    int unique_matches = 0;
    int processed_count = 0;
    int matched_values[REQUIRED_MATCHES];

    while (unique_matches < REQUIRED_MATCHES) {
        int n;
        DWORD bytesRead;

        if (!ReadFile(pipes->parent_to_child_read, &n, sizeof(int), &bytesRead, NULL)) {
            fprintf(stderr, "[CHILD] Error reading from pipe\n");
            break;
        }

        if (bytesRead == 0) {
            printf("[CHILD] Parent closed connection\n");
            break;
        }

        processed_count++;

        int system[MAX_RESULTS];
        int size;
        get_reduced_residue_system(n, system, &size);

        int matches = is_prime(n);

        printf("[CHILD] Received n=%d, phi(n)=%d, %s\n",
               n, size, matches ? "MATCH (prime)" : "no match");

        if (matches) {
            int is_unique = 1;
            for (int i = 0; i < unique_matches; i++) {
                if (matched_values[i] == n) {
                    is_unique = 0;
                    break;
                }
            }

            if (is_unique) {
                matched_values[unique_matches++] = n;
                printf("[CHILD] ★ New unique match! Total unique matches: %d/%d\n",
                       unique_matches, REQUIRED_MATCHES);
            }
        }

        DWORD bytesWritten;

        if (!WriteFile(pipes->child_to_parent_write, &size, sizeof(int), &bytesWritten, NULL)) {
            fprintf(stderr, "[CHILD] Error sending size\n");
            break;
        }

        if (!WriteFile(pipes->child_to_parent_write, system, size * sizeof(int), &bytesWritten, NULL)) {
            fprintf(stderr, "[CHILD] Error sending system\n");
            break;
        }

        if (!WriteFile(pipes->child_to_parent_write, &matches, sizeof(int), &bytesWritten, NULL)) {
            fprintf(stderr, "[CHILD] Error sending match flag\n");
            break;
        }
    }

    printf("\n[CHILD] Target reached! Processed %d values, found %d unique matches\n",
           processed_count, unique_matches);
    printf("[CHILD] Shutting down...\n");

    CloseHandle(pipes->parent_to_child_read);
    CloseHandle(pipes->child_to_parent_write);

    return 0;
}

int main() {
    printf("   BIDIRECTIONAL PIPE COMMUNICATION\n");
    printf("   Reduced Residue System Calculator\n");

    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    PipeHandles pipes;

    HANDLE p2c_read, p2c_write;
    if (!CreatePipe(&p2c_read, &p2c_write, &sa, 0)) {
        fprintf(stderr, "Failed to create parent->child pipe\n");
        return 1;
    }

    HANDLE c2p_read, c2p_write;
    if (!CreatePipe(&c2p_read, &c2p_write, &sa, 0)) {
        fprintf(stderr, "Failed to create child->parent pipe\n");
        return 1;
    }

    pipes.parent_to_child_read = p2c_read;
    pipes.parent_to_child_write = p2c_write;
    pipes.child_to_parent_read = c2p_read;
    pipes.child_to_parent_write = c2p_write;

    printf("\n[PARENT] Pipes created successfully\n");
    printf("[PARENT] Parent process ID: %lu\n", GetCurrentProcessId());

    HANDLE hThread = CreateThread(NULL, 0, child_process, &pipes, 0, NULL);
    if (hThread == NULL) {
        fprintf(stderr, "Failed to create child thread\n");
        return 1;
    }

    printf("[PARENT] Child thread created\n");
    printf("[PARENT] Starting to send random values...\n\n");

    srand((unsigned int)time(NULL));

    int sent_count = 0;
    int child_finished = 0;

    while (!child_finished) {
        DWORD exitCode;
        if (GetExitCodeThread(hThread, &exitCode) && exitCode != STILL_ACTIVE) {
            printf("[PARENT] Child thread finished\n");
            break;
        }

        int n = (rand() % 199) + 2;
        sent_count++;

        DWORD bytesWritten;
        if (!WriteFile(pipes.parent_to_child_write, &n, sizeof(int), &bytesWritten, NULL)) {
            printf("[PARENT] Child has terminated\n");
            break;
        }
        printf("[PARENT] Sent n=%d to child\n", n);

        int size;
        DWORD bytesRead;

        if (!ReadFile(pipes.child_to_parent_read, &size, sizeof(int), &bytesRead, NULL) || bytesRead == 0) {
            printf("[PARENT] Child has terminated\n");
            child_finished = 1;
            break;
        }

        int system[MAX_RESULTS];
        if (!ReadFile(pipes.child_to_parent_read, system, size * sizeof(int), &bytesRead, NULL)) {
            printf("[PARENT] Error reading system, child probably finished\n");
            child_finished = 1;
            break;
        }

        int matches;
        if (!ReadFile(pipes.child_to_parent_read, &matches, sizeof(int), &bytesRead, NULL)) {
            printf("[PARENT] Error reading match flag, child probably finished\n");
            child_finished = 1;
            break;
        }

        printf("[PARENT] Received reduced residue system: size=%d", size);
        if (size <= 10) {
            printf(", elements={");
            for (int i = 0; i < size; i++) {
                printf("%d%s", system[i], i < size - 1 ? "," : "");
            }
            printf("}");
        }
        printf("\n\n");

        Sleep(50);  // Small delay
    }
    printf("[PARENT] Stopping communication...\n");

    WaitForSingleObject(hThread, INFINITE);

    CloseHandle(hThread);
    CloseHandle(p2c_read);
    CloseHandle(p2c_write);
    CloseHandle(c2p_read);
    CloseHandle(c2p_write);

    printf("Communication finished!\n");
    printf("Total values sent: %d\n", sent_count);

    return 0;
}

#else

int main() {
    printf("   BIDIRECTIONAL PIPE COMMUNICATION\n");
    printf("   Reduced Residue System Calculator\n");

    int p2c[2];
    int c2p[2];

    // Create pipes
    if (pipe(p2c) == -1) {
        perror("pipe p2c");
        return 1;
    }

    if (pipe(c2p) == -1) {
        perror("pipe c2p");
        return 1;
    }

    printf("\n[PARENT] Pipes created successfully\n");
    printf("[PARENT] Parent process ID: %d\n", getpid());

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        printf("\n[CHILD] Child process started (PID: %d)\n", getpid());

        close(p2c[1]);
        close(c2p[0]);

        int unique_matches = 0;
        int processed_count = 0;
        int matched_values[REQUIRED_MATCHES];

        while (unique_matches < REQUIRED_MATCHES) {
            int n;
            ssize_t bytesRead = read(p2c[0], &n, sizeof(int));

            if (bytesRead <= 0) {
                printf("[CHILD] Parent closed connection\n");
                break;
            }

            processed_count++;

            int system[MAX_RESULTS];
            int size;
            get_reduced_residue_system(n, system, &size);
            int matches = is_prime(n);

            printf("[CHILD] Received n=%d, phi(n)=%d, %s\n",
                   n, size, matches ? "MATCH (prime)" : "no match");

            if (matches) {
                int is_unique = 1;
                for (int i = 0; i < unique_matches; i++) {
                    if (matched_values[i] == n) {
                        is_unique = 0;
                        break;
                    }
                }

                if (is_unique) {
                    matched_values[unique_matches++] = n;
                    printf("[CHILD] ★ New unique match! Total unique matches: %d/%d\n",
                           unique_matches, REQUIRED_MATCHES);
                }
            }

            write(c2p[1], &size, sizeof(int));
            write(c2p[1], system, size * sizeof(int));
            write(c2p[1], &matches, sizeof(int));
        }

        printf("\n[CHILD] Target reached! Processed %d values, found %d unique matches\n",
               processed_count, unique_matches);
        printf("[CHILD] Shutting down...\n");

        close(p2c[0]);
        close(c2p[1]);
        exit(0);
    } else {
        close(p2c[0]);
        close(c2p[1]);

        printf("[PARENT] Child process created (PID: %d)\n", pid);
        printf("[PARENT] Starting to send random values...\n\n");

        srand((unsigned int)time(NULL));

        int sent_count = 0;

        while (1) {
            int n = (rand() % 199) + 2;
            sent_count+;

            if (write(p2c[1], &n, sizeof(int)) <= 0) {
                printf("[PARENT] Child has terminated\n");
                break;
            }

            printf("[PARENT] Sent n=%d to child\n", n);

            int size;
            if (read(c2p[0], &size, sizeof(int)) <= 0) {
                printf("[PARENT] Child has terminated\n");
                break;
            }

            int system[MAX_RESULTS];
            if (read(c2p[0], system, size * sizeof(int)) <= 0) {
                printf("[PARENT] Error reading system\n");
                break;
            }

            int matches;
            if (read(c2p[0], &matches, sizeof(int)) <= 0) {
                printf("[PARENT] Error reading match flag\n");
                break;
            }

            printf("[PARENT] Received reduced residue system: size=%d", size);
            if (size <= 10) {
                printf(", elements={");
                for (int i = 0; i < size; i++) {
                    printf("%d%s", system[i], i < size - 1 ? "," : "");
                }
                printf("}");
            }
            printf("\n\n");

            usleep(50000);
        }

        wait(NULL);

        close(p2c[1]);
        close(c2p[0]);
        printf("Communication finished!\n");
        printf("Total values sent: %d\n", sent_count);
    }

    return 0;
}

#endif