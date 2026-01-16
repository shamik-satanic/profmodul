#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#define PIPE_NAME "\\\\.\\pipe\\my_named_pipe"
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#define PIPE_NAME "/tmp/my_named_pipe"
#endif

#define MAX_STRING_LEN 100
#define MIN_STRING_LEN 1
#define REQUIRED_SAME_LENGTH 5

typedef struct {
    int length;
    int count;
} LengthCounter;

#ifdef _WIN32

void run_server() {
    printf("   SERVER: Named Pipe Communication\n");

    HANDLE hPipe;
    char buffer[MAX_STRING_LEN + 1];
    DWORD bytesRead;

    printf("Creating named pipe: %s\n", PIPE_NAME);
    hPipe = CreateNamedPipe(
            PIPE_NAME,
            PIPE_ACCESS_INBOUND,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            1,
            0,
            MAX_STRING_LEN + 1,
            0,
            NULL
    );

    if (hPipe == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "Failed to create named pipe. Error: %lu\n", GetLastError());
        return;
    }

    printf("Named pipe created successfully!\n");
    printf("Waiting for client connection...\n\n");

    if (!ConnectNamedPipe(hPipe, NULL)) {
        if (GetLastError() != ERROR_PIPE_CONNECTED) {
            fprintf(stderr, "Failed to connect to client. Error: %lu\n", GetLastError());
            CloseHandle(hPipe);
            return;
        }
    }

    printf("Client connected!\n\n");
    printf("Waiting for strings... (need %d strings of same length)\n\n", REQUIRED_SAME_LENGTH);

    LengthCounter counters[MAX_STRING_LEN + 1] = {0};
    int total_strings = 0;
    int found_length = -1;

    while (1) {
        if (ReadFile(hPipe, buffer, MAX_STRING_LEN + 1, &bytesRead, NULL)) {
            if (bytesRead == 0) {
                printf("Client disconnected.\n");
                break;
            }

            buffer[bytesRead] = '\0';
            int len = (int)bytesRead;

            total_strings++;
            counters[len].length = len;
            counters[len].count++;

            printf("String #%d: length=%d, content=\"%s\"\n",
                   total_strings, len, buffer);
            printf("  Count for length %d: %d\n", len, counters[len].count);

            if (counters[len].count >= REQUIRED_SAME_LENGTH) {
                found_length = len;
                printf("\n========================================\n");
                printf("SUCCESS! Received %d strings of length %d\n",
                       counters[len].count, len);
                printf("========================================\n");
                break;
            }
            printf("\n");
        } else {
            DWORD error = GetLastError();
            if (error == ERROR_BROKEN_PIPE) {
                printf("Client disconnected (broken pipe).\n");
            } else {
                fprintf(stderr, "ReadFile failed. Error: %lu\n", error);
            }
            break;
        }
    }

    DisconnectNamedPipe(hPipe);
    CloseHandle(hPipe);

    printf("\nServer statistics:\n");
    printf("Total strings received: %d\n", total_strings);
    if (found_length != -1) {
        printf("Termination condition met: %d strings of length %d\n",
               counters[found_length].count, found_length);
    }
    printf("\nServer shutting down...\n");
}

void run_client() {
    printf("   CLIENT: Named Pipe Communication\n");

    HANDLE hPipe;

    printf("Connecting to server pipe: %s\n", PIPE_NAME);

    while (1) {
        hPipe = CreateFile(
                PIPE_NAME,
                GENERIC_WRITE,
                0,
                NULL,
                OPEN_EXISTING,
                0,
                NULL
        );

        if (hPipe != INVALID_HANDLE_VALUE) {
            break;
        }

        if (GetLastError() != ERROR_PIPE_BUSY) {
            fprintf(stderr, "Could not open pipe. Error: %lu\n", GetLastError());
            printf("Make sure the server is running!\n");
            return;
        }

        printf("Waiting for server...\n");
        Sleep(1000);
    }

    printf("Connected to server!\n\n");

    srand((unsigned int)time(NULL));

    int strings_sent = 0;

    printf("Sending random-length strings...\n\n");

    while (1) {
        // Generate random length [1..100]
        int length = (rand() % MAX_STRING_LEN) + MIN_STRING_LEN;

        char message[MAX_STRING_LEN + 1];
        for (int i = 0; i < length; i++) {
            message[i] = 'A' + (rand() % 26);
        }
        message[length] = '\0';

        DWORD bytesWritten;
        if (!WriteFile(hPipe, message, length, &bytesWritten, NULL)) {
            DWORD error = GetLastError();
            if (error == ERROR_NO_DATA || error == ERROR_PIPE_NOT_CONNECTED) {
                printf("\nServer terminated the connection.\n");
            } else {
                fprintf(stderr, "\nWriteFile failed. Error: %lu\n", error);
            }
            break;
        }
        strings_sent++;
        printf("Sent string #%d: length=%d\n", strings_sent, length);

        Sleep(100);
    }

    CloseHandle(hPipe);

    printf("\nClient statistics:\n");
    printf("Total strings sent: %d\n", strings_sent);
    printf("\nClient shutting down...\n");
}

#else

void run_server() {

    printf("   SERVER: Named Pipe Communication\n");


    int fd;
    char buffer[MAX_STRING_LEN + 1];

    unlink(PIPE_NAME);

    printf("Creating named pipe: %s\n", PIPE_NAME);
    if (mkfifo(PIPE_NAME, 0666) == -1) {
        perror("mkfifo");
        return;
    }

    printf("Named pipe created successfully!\n");
    printf("Waiting for client connection...\n\n");

    fd = open(PIPE_NAME, O_RDONLY);
    if (fd == -1) {
        perror("open");
        unlink(PIPE_NAME);
        return;
    }

    printf("Client connected!\n\n");
    printf("Waiting for strings... (need %d strings of same length)\n\n", REQUIRED_SAME_LENGTH);

    LengthCounter counters[MAX_STRING_LEN + 1] = {0};
    int total_strings = 0;
    int found_length = -1;

    while (1) {
        ssize_t bytesRead = read(fd, buffer, MAX_STRING_LEN);

        if (bytesRead <= 0) {
            if (bytesRead == 0) {
                printf("Client disconnected.\n");
            } else {
                perror("read");
            }
            break;
        }

        buffer[bytesRead] = '\0';
        int len = (int)bytesRead;

        total_strings++;
        counters[len].length = len;
        counters[len].count++;

        printf("String #%d: length=%d, content=\"%s\"\n",
               total_strings, len, buffer);
        printf("  Count for length %d: %d\n", len, counters[len].count);

        if (counters[len].count >= REQUIRED_SAME_LENGTH) {
            found_length = len;
            printf("SUCCESS! Received %d strings of length %d\n",
                   counters[len].count, len);
            break;
        }
        printf("\n");
    }

    close(fd);
    unlink(PIPE_NAME);

    printf("\nServer statistics:\n");
    printf("Total strings received: %d\n", total_strings);
    if (found_length != -1) {
        printf("Termination condition met: %d strings of length %d\n",
               counters[found_length].count, found_length);
    }
    printf("\nServer shutting down...\n");
}

void run_client() {
    printf("========================================\n");
    printf("   CLIENT: Named Pipe Communication\n");
    printf("========================================\n\n");

    int fd;

    printf("Connecting to server pipe: %s\n", PIPE_NAME);

    while (access(PIPE_NAME, F_OK) == -1) {
        printf("Waiting for server...\n");
        sleep(1);
    }

    fd = open(PIPE_NAME, O_WRONLY);
    if (fd == -1) {
        perror("open");
        printf("Make sure the server is running!\n");
        return;
    }

    printf("Connected to server!\n\n");

    srand((unsigned int)time(NULL));

    int strings_sent = 0;

    printf("Sending random-length strings...\n\n");

    while (1) {

        int length = (rand() % MAX_STRING_LEN) + MIN_STRING_LEN;

        char message[MAX_STRING_LEN + 1];
        for (int i = 0; i < length; i++) {
            message[i] = 'A' + (rand() % 26);
        }
        message[length] = '\0';

        ssize_t bytesWritten = write(fd, message, length);
        if (bytesWritten == -1) {
            perror("write");
            printf("\nServer terminated the connection.\n");
            break;
        }

        strings_sent++;
        printf("Sent string #%d: length=%d\n", strings_sent, length);

        // Small delay between sends
        usleep(100000);
    }

    close(fd);

    printf("\nClient statistics:\n");
    printf("Total strings sent: %d\n", strings_sent);
    printf("\nClient shutting down...\n");
}

#endif

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage:\n");
        fprintf(stderr, "  %s server   - Run as server\n", argv[0]);
        fprintf(stderr, "  %s client   - Run as client\n", argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "server") == 0) {
        run_server();
    } else if (strcmp(argv[1], "client") == 0) {
        run_client();
    } else {
        fprintf(stderr, "Unknown mode: %s\n", argv[1]);
        fprintf(stderr, "Use 'server' or 'client'\n");
        return 1;
    }
    return 0;
}