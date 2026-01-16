#include <stdio.h>
#include <stdlib.h>
#include <string.h>


void print_file_state(FILE *fp, int iteration) {
    if (fp == NULL) {
        printf("FILE pointer is NULL\n");
        return;
    }

    printf("\n=== Iteration %d: FILE State ===\n", iteration);

    long pos = ftell(fp);
    printf("Current position (ftell): %ld\n", pos);

    int eof_status = feof(fp);
    printf("EOF indicator (feof): %d\n", eof_status);

    int error_status = ferror(fp);
    printf("Error indicator (ferror): %d\n", error_status);

    printf("\n\n");
}

int main(int argc, char *argv[]) {
    const char *filepath;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file_path>\n", argv[0]);
        fprintf(stderr, "Example: %s data.bin\n", argv[0]);
        return 1;
    }

    filepath = argv[1];
    FILE *fp = NULL;

    unsigned char data[] = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5};
    size_t data_size = sizeof(data);

    fp = fopen(filepath, "wb");
    if (fp == NULL) {
        perror("Error opening file for writing");
        return 1;
    }

    size_t written = fwrite(data, 1, data_size, fp);
    if (written != data_size) {
        fprintf(stderr, "Write error: written %zu of %zu bytes\n", written, data_size);
        fclose(fp);
        return 1;
    }

    printf("File '%s' created, written %zu bytes\n", filepath, written);

    if (fclose(fp) != 0) {
        perror("Error closing file after writing");
        return 1;
    }

    fp = fopen(filepath, "rb");
    if (fp == NULL) {
        perror("Error opening file for reading");
        return 1;
    }

    unsigned char byte;
    int iteration = 0;

    printf("File contents:\n");
    while (fread(&byte, 1, 1, fp) == 1) {
        printf("Byte %d: %u\n", iteration, byte);
        print_file_state(fp, iteration);
        iteration++;
    }

    if (ferror(fp)) {
        fprintf(stderr, "Error reading file\n");
        fclose(fp);
        return 1;
    }

    if (fclose(fp) != 0) {
        perror("Error closing file after byte-by-byte reading");
        return 1;
    }

    fp = fopen(filepath, "rb");
    if (fp == NULL) {
        perror("Error reopening file");
        return 1;
    }

    if (fseek(fp, 3, SEEK_SET) != 0) {
        perror("fseek error");
        fclose(fp);
        return 1;
    }

    printf("Pointer moved to position 3 (SEEK_SET)\n");
    printf("Current position: %ld\n\n", ftell(fp));

    // Read 4 bytes
    unsigned char buffer[4];
    memset(buffer, 0, sizeof(buffer));

    size_t read_count = fread(buffer, 1, 4, fp);

    printf("Read %zu bytes from file\n", read_count);
    printf("\nBuffer contents after fread:\n");
    for (size_t i = 0; i < 4; i++) {
        printf("buffer[%zu] = %u\n", i, buffer[i]);
    }

    printf("After fseek(fp, 3, SEEK_SET) pointer is set to the 4th byte\n");
    printf("(index 3, since numbering starts from 0).\n");
    printf("Original sequence: 3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5\n");
    printf("                  [0][1][2][3][4][5][6][7][8][9][10]\n");
    printf("After fseek position at index 3, fread reads 4 bytes:\n");
    printf("Buffer will contain: 1, 5, 9, 2 (indices 3, 4, 5, 6)\n");

    if (fclose(fp) != 0) {
        perror("Error closing file");
        return 1;
    }

    return 0;
}