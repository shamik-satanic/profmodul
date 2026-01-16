#include <windows.h>
#include <stdio.h>
#include <string.h>

#define PIPE_NAME "\\\\.\\pipe\\priority_pipe"
#define BUFFER_SIZE 512

typedef enum {
    LOW_PRIORITY = 1,
    MEDIUM_PRIORITY,
    HIGH_PRIORITY
} MessagePriority;

typedef struct {
    int priority;
    char data[BUFFER_SIZE];
} Message;

void handle_high_priority(const char* data) {
    printf("HIGH PRIORITY HANDLER: Processing urgent message: '%s'\n", data);
    printf("    -> Immediate action required!\n");
}

void handle_medium_priority(const char* data) {
    printf("MEDIUM PRIORITY HANDLER: Processing normal message: '%s'\n", data);
    printf("    -> Standard processing...\n");
}

void handle_low_priority(const char* data) {
    printf("LOW PRIORITY HANDLER: Processing background message: '%s'\n", data);
    printf("    -> Background task, can wait...\n");
}


int reader_process() {
    HANDLE hPipe;
    Message msg;
    DWORD bytesRead;

    hPipe = CreateFileA(
            PIPE_NAME,
            GENERIC_READ,
            0,
            NULL,
            OPEN_EXISTING,
            0,
            NULL
    );

    if (hPipe == INVALID_HANDLE_VALUE) {
        printf("Reader: failed to open pipe\n");
        return 1;
    }

    while (ReadFile(hPipe, &msg, sizeof(msg), &bytesRead, NULL)) {

        if (strcmp(msg.data, "END") == 0) {
            printf("Reader: END message received, shutting down.\n");
            break;
        }

        switch (msg.priority) {
            case HIGH_PRIORITY:
                handle_high_priority(msg.data);
                break;
            case MEDIUM_PRIORITY:
                handle_medium_priority(msg.data);
                break;
            case LOW_PRIORITY:
                handle_low_priority(msg.data);
                break;
        }
        printf("\n");
    }

    CloseHandle(hPipe);
    return 0;
}

int writer_process(char *exePath) {
    HANDLE hPipe;
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    DWORD bytesWritten;

    Message messages[] = {
            {HIGH_PRIORITY, "System shutdown requested"},
            {MEDIUM_PRIORITY, "User login successful"},
            {LOW_PRIORITY, "Daily backup completed"},
            {HIGH_PRIORITY, "CPU usage critical: 95%"},
            {MEDIUM_PRIORITY, "New email received"},
            {LOW_PRIORITY, "Log file rotated"},
            {LOW_PRIORITY, "END"}
    };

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
        printf("Writer: CreateNamedPipe failed\n");
        return 1;
    }

    char cmdLine[MAX_PATH];
    snprintf(cmdLine, MAX_PATH, "\"%s\" reader", exePath);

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
        printf("Writer: CreateProcess failed\n");
        CloseHandle(hPipe);
        return 1;
    }

    ConnectNamedPipe(hPipe, NULL);

    printf("WRITER: Sending messages...\n\n");

    for (int i = 0; i < sizeof(messages)/sizeof(messages[0]); i++) {
        WriteFile(hPipe, &messages[i], sizeof(Message), &bytesWritten, NULL);
        Sleep(200);
    }

    CloseHandle(hPipe);

    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "reader") == 0) {
        return reader_process();
    }
    return writer_process(argv[0]);
}
