#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUFFER_SIZE 4096

int copy_file(const char *source, const char *destination) {
    FILE *src_file = NULL;
    FILE *dst_file = NULL;
    unsigned char buffer[BUFFER_SIZE];
    size_t bytes_read, bytes_written;
    size_t total_bytes = 0;
    int result = 0;

    src_file = fopen(source, "rb");
    if (src_file == NULL) {
        perror("Error opening source file");
        return -1;
    }

    dst_file = fopen(destination, "wb");
    if (dst_file == NULL) {
        perror("Error opening destination file");
        fclose(src_file);
        return -1;
    }

    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, src_file)) > 0) {
        bytes_written = fwrite(buffer, 1, bytes_read, dst_file);

        if (bytes_written != bytes_read) {
            fprintf(stderr, "Error: Write failed. Expected %zu bytes, wrote %zu bytes\n",
                    bytes_read, bytes_written);
            result = -1;
            break;
        }

        total_bytes += bytes_written;
    }

    if (ferror(src_file)) {
        perror("Error reading source file");
        result = -1;
    }

    if (ferror(dst_file)) {
        perror("Error writing to destination file");
        result = -1;
    }

    if (fclose(src_file) != 0) {
        perror("Error closing source file");
        result = -1;
    }

    if (fclose(dst_file) != 0) {
        perror("Error closing destination file");
        result = -1;
    }

    if (result == 0) {
        printf("File copied successfully!\n");
        printf("Total bytes copied: %zu\n", total_bytes);
    }

    return result;
}

int verify_files(const char *file1, const char *file2) {
    FILE *f1 = NULL;
    FILE *f2 = NULL;
    unsigned char buf1[BUFFER_SIZE];
    unsigned char buf2[BUFFER_SIZE];
    size_t read1, read2;
    int result = 1;

    f1 = fopen(file1, "rb");
    if (f1 == NULL) {
        perror("Error opening first file for verification");
        return 0;
    }

    f2 = fopen(file2, "rb");
    if (f2 == NULL) {
        perror("Error opening second file for verification");
        fclose(f1);
        return 0;
    }

    while (1) {
        read1 = fread(buf1, 1, BUFFER_SIZE, f1);
        read2 = fread(buf2, 1, BUFFER_SIZE, f2);

        if (read1 != read2) {
            result = 0;
            break;
        }

        if (read1 == 0) {
            break;
        }

        if (memcmp(buf1, buf2, read1) != 0) {
            result = 0;
            break;
        }
    }

    fclose(f1);
    fclose(f2);

    return result;
}

int main(int argc, char *argv[]) {

    if (argc != 3) {
        fprintf(stderr, "Usage: %s <source_file> <destination_file>\n", argv[0]);
        fprintf(stderr, "Example: %s input.txt output.txt\n", argv[0]);
        fprintf(stderr, "Example: %s C:\\data\\file.bin D:\\backup\\file.bin\n", argv[0]);
        return 1;
    }

    const char *source = argv[1];
    const char *destination = argv[2];

    printf("Source:      %s\n", source);
    printf("Destination: %s\n\n", destination);

    if (strcmp(source, destination) == 0) {
        fprintf(stderr, "Error: Source and destination files are the same!\n");
        return 1;
    }

    printf("Copying file...\n");
    if (copy_file(source, destination) != 0) {
        fprintf(stderr, "Copy operation failed!\n");
        return 1;
    }

    printf("\nVerifying copied file...\n");
    if (verify_files(source, destination)) {
        printf("Verification successful! Files are identical.\n");
    } else {
        fprintf(stderr, "Verification failed! Files differ.\n");
        return 1;
    }

    return 0;
}