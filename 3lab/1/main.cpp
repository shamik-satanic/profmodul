#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

#define BUFFER_SIZE 1024

#ifdef _WIN32

void child_process() {
    Sleep(50);
    printf("\n--- CHILD PROCESS STARTED ---\n");
    printf("Child PID: %lu\n", GetCurrentProcessId());

    HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);

    printf("Child reading from pipe...\n");

    char buffer[BUFFER_SIZE];
    DWORD bytesRead;

    if (ReadFile(hStdin, buffer, sizeof(buffer) - 1, &bytesRead, NULL)) {
        buffer[bytesRead] = '\0';

        printf("Child read %lu bytes\n\n", bytesRead);
        printf("--- MESSAGE FROM PARENT ---\n");
        printf("%s\n", buffer);
        printf("--- END OF MESSAGE ---\n");
    } else {
        fprintf(stderr, "Child: Error reading from pipe: %lu\n", GetLastError());
    }

    printf("--- CHILD PROCESS FINISHED ---\n");
}

int main(int argc, char *argv[]) {
    // Check if this is the child process
    if (argc > 1 && strcmp(argv[1], "child") == 0) {
        child_process();
        return 0;
    }

    HANDLE hReadPipe, hWritePipe;
    SECURITY_ATTRIBUTES sa;

    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        fprintf(stderr, "Error creating pipe: %lu\n", GetLastError());
        return 1;
    }

    printf("Pipe created successfully!\n\n");

    char message[BUFFER_SIZE];
    printf("Enter message to send to child process: ");
    fflush(stdout);

    if (fgets(message, sizeof(message), stdin) == NULL) {
        strcpy(message, "Hello from parent process!");
    }

    size_t len = strlen(message);
    if (len > 0 && message[len-1] == '\n') {
        message[len-1] = '\0';
        len--;
    }

    printf("\n--- PARENT PROCESS ---\n");
    printf("Parent PID: %lu\n", GetCurrentProcessId());
    printf("Message: \"%s\"\n", message);
    printf("Message length: %zu bytes\n", len);
    printf("Writing to pipe...\n");

    DWORD bytesWritten;
    if (!WriteFile(hWritePipe, message, (DWORD)len, &bytesWritten, NULL)) {
        fprintf(stderr, "Error writing to pipe: %lu\n", GetLastError());
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return 1;
    }

    printf("Parent wrote %lu bytes to pipe\n", bytesWritten);

    CloseHandle(hWritePipe);

    // Create child process
    STARTUPINFO si;
    PROCESS_INFORMATION pi;

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.hStdInput = hReadPipe;  // Child inherits read end
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.dwFlags |= STARTF_USESTDHANDLES;

    ZeroMemory(&pi, sizeof(pi));

    char cmdLine[512];
    snprintf(cmdLine, sizeof(cmdLine), "\"%s\" child", argv[0]);

    printf("Creating child process...\n");

    if (!CreateProcess(NULL, cmdLine, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        fprintf(stderr, "Error creating child process: %lu\n", GetLastError());
        CloseHandle(hReadPipe);
        return 1;
    }

    printf("Child process created (PID: %lu)\n", pi.dwProcessId);

    CloseHandle(hReadPipe);

    printf("Waiting for child process...\n");
    Sleep(100);
    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    printf("Child process exited with code: %lu\n", exitCode);
    printf("Parent process finished!\n");

    return 0;
}

#else

int main(int argc, char *argv[]) {
    int pipefd[2];
    pid_t pid;

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return 1;
    }

    printf("Pipe created successfully!\n");
    printf("Read end: fd %d\n", pipefd[0]);
    printf("Write end: fd %d\n\n", pipefd[1]);

    char message[BUFFER_SIZE];
    printf("Enter message to send to child process: ");
    fflush(stdout);

    if (fgets(message, sizeof(message), stdin) == NULL) {
        strcpy(message, "Hello from parent process!");
    }

    size_t len = strlen(message);
    if (len > 0 && message[len-1] == '\n') {
        message[len-1] = '\0';
        len--;
    }

    pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid > 0) {
        printf("\n--- PARENT PROCESS ---\n");
        printf("Parent PID: %d\n", getpid());
        printf("Message: \"%s\"\n", message);
        printf("Message length: %zu bytes\n", len);

        close(pipefd[0]);

        printf("Writing to pipe...\n");
        ssize_t bytesWritten = write(pipefd[1], message, len);
        if (bytesWritten == -1) {
            perror("write");
            close(pipefd[1]);
            return 1;
        }

        printf("Parent wrote %zd bytes to pipe\n", bytesWritten);

        close(pipefd[1]);

        printf("Child process created (PID: %d)\n", pid);
        printf("Waiting for child process...\n");

        int status;
        wait(&status);

        if (WIFEXITED(status)) {
            printf("Child process exited with code: %d\n", WEXITSTATUS(status));
        }
        printf("Parent process finished!\n");

    } else {
        printf("\n--- CHILD PROCESS STARTED ---\n");
        printf("Child PID: %d\n", getpid());

        close(pipefd[1]);
        printf("Child reading from pipe...\n");
        char buffer[BUFFER_SIZE];
        ssize_t bytesRead = read(pipefd[0], buffer, sizeof(buffer) - 1);

        if (bytesRead == -1) {
            perror("read");
            close(pipefd[0]);
            exit(1);
        }

        buffer[bytesRead] = '\0';

        printf("Child read %zd bytes from pipe\n\n", bytesRead);
        printf("--- MESSAGE FROM PARENT ---\n");
        printf("%s\n", buffer);
        printf("--- END OF MESSAGE ---\n");
        printf("--- CHILD PROCESS FINISHED ---\n");
        close(pipefd[0]);

        exit(0);
    }
    return 0;
}
#endif