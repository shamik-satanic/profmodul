#include <windows.h>
#include <stdio.h>
#include <string.h>

#define PIPE_NAME "\\\\.\\pipe\\my_pipe"
#define BUFFER_SIZE 1024

int child_process() {
    HANDLE hPipe;
    char buffer[BUFFER_SIZE];
    DWORD bytesRead;

    while (1) {
        hPipe = CreateFileA(
                PIPE_NAME,
                GENERIC_READ,
                0,
                NULL,
                OPEN_EXISTING,
                0,
                NULL
        );

        if (hPipe != INVALID_HANDLE_VALUE)
            break;

        Sleep(100);
    }

    if (!ReadFile(hPipe, buffer, BUFFER_SIZE - 1, &bytesRead, NULL)) {
        printf("ReadFile failed\n");
        CloseHandle(hPipe);
        return 1;
    }

    buffer[bytesRead] = '\0';
    printf("message from parent process: %s\n", buffer);

    CloseHandle(hPipe);
    return 0;
}

int parent_process(char *exePath) {
    HANDLE hPipe;
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    const char *message = "Hello, this is a message from pipe";
    DWORD bytesWritten;

    si.cb = sizeof(si);

    hPipe = CreateNamedPipeA(
            PIPE_NAME,
            PIPE_ACCESS_OUTBOUND,
            PIPE_TYPE_MESSAGE | PIPE_WAIT,
            1,
            BUFFER_SIZE,
            BUFFER_SIZE,
            0,
            NULL
    );

    if (hPipe == INVALID_HANDLE_VALUE) {
        printf("CreateNamedPipe failed\n");
        return 1;
    }

    char cmdLine[MAX_PATH];
    snprintf(cmdLine, MAX_PATH, "\"%s\" child", exePath);

    if (!CreateProcessA(
            NULL,
            cmdLine,
            NULL,
            NULL,
            FALSE,
            0,
            NULL,
            NULL,
            &si,
            &pi
    )) {
        printf("CreateProcess failed\n");
        CloseHandle(hPipe);
        return 1;
    }

    ConnectNamedPipe(hPipe, NULL);

    WriteFile(
            hPipe,
            message,
            (DWORD)strlen(message),
            &bytesWritten,
            NULL
    );

    CloseHandle(hPipe);

    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "child") == 0) {
        return child_process();
    }

    return parent_process(argv[0]);
}
