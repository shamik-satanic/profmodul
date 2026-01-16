#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

int is_prime(unsigned char n) {
    if (n < 2) return 0;
    if (n == 2) return 1;
    if (n % 2 == 0) return 0;

    for (unsigned char i = 3; i * i <= n; i += 2) {
        if (n % i == 0) return 0;
    }
    return 1;
}

int has_prime_byte(unsigned char bytes[4]) {
    for (int i = 0; i < 4; i++) {
        if (is_prime(bytes[i])) {
            return 1;
        }
    }
    return 0;
}

int mode_xor8(const char *filepath) {
    FILE *fp = fopen(filepath, "rb");
    if (fp == NULL) {
        perror("Error opening file");
        return -1;
    }

    unsigned char result = 0;
    unsigned char byte;
    size_t count = 0;

    while (fread(&byte, 1, 1, fp) == 1) {
        result ^= byte;
        count++;
    }

    if (ferror(fp)) {
        perror("Error reading file");
        fclose(fp);
        return -1;
    }

    fclose(fp);

    printf("=== XOR8 Mode ===\n");
    printf("Total bytes processed: %zu\n", count);
    printf("XOR of all bytes: 0x%02X (%u)\n", result, result);

    return 0;
}

int mode_xorodd(const char *filepath) {
    FILE *fp = fopen(filepath, "rb");
    if (fp == NULL) {
        perror("Error opening file");
        return -1;
    }

    uint32_t result = 0;
    unsigned char bytes[4];
    size_t sequences_processed = 0;
    size_t sequences_with_prime = 0;

    while (fread(bytes, 1, 4, fp) == 4) {
        sequences_processed++;

        if (has_prime_byte(bytes)) {
            uint32_t value = ((uint32_t)bytes[0]) |
                             ((uint32_t)bytes[1] << 8) |
                             ((uint32_t)bytes[2] << 16) |
                             ((uint32_t)bytes[3] << 24);

            result ^= value;
            sequences_with_prime++;

            printf("Sequence %zu: [%02X %02X %02X %02X] = 0x%08X (has prime byte)\n",
                   sequences_with_prime, bytes[0], bytes[1], bytes[2], bytes[3], value);
        }
    }

    if (ferror(fp)) {
        perror("Error reading file");
        fclose(fp);
        return -1;
    }

    fclose(fp);

    printf("\n=== XORODD Mode ===\n");
    printf("Total 4-byte sequences: %zu\n", sequences_processed);
    printf("Sequences with prime bytes: %zu\n", sequences_with_prime);
    printf("XOR result: 0x%08X (%u)\n", result, result);

    return 0;
}

int mode_mask(const char *filepath, uint32_t mask) {
    FILE *fp = fopen(filepath, "rb");
    if (fp == NULL) {
        perror("Error opening file");
        return -1;
    }

    unsigned char bytes[4];
    size_t total_sequences = 0;
    size_t matching_count = 0;

    printf("=== MASK Mode ===\n");
    printf("Mask: 0x%08X\n\n", mask);

    while (fread(bytes, 1, 4, fp) == 4) {
        total_sequences++;

        uint32_t value = ((uint32_t)bytes[0]) |
                         ((uint32_t)bytes[1] << 8) |
                         ((uint32_t)bytes[2] << 16) |
                         ((uint32_t)bytes[3] << 24);

        if ((value & mask) == mask) {
            matching_count++;
            printf("Match %zu: [%02X %02X %02X %02X] = 0x%08X\n",
                   matching_count, bytes[0], bytes[1], bytes[2], bytes[3], value);
        }
    }

    if (ferror(fp)) {
        perror("Error reading file");
        fclose(fp);
        return -1;
    }

    fclose(fp);

    printf("\nTotal 4-byte sequences: %zu\n", total_sequences);
    printf("Matching sequences: %zu\n", matching_count);

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <file_path> <mode> [mask]\n\n", argv[0]);
        fprintf(stderr, "Modes:\n");
        fprintf(stderr, "  xor8           - XOR all bytes in file\n");
        fprintf(stderr, "  xorodd         - XOR 4-byte sequences with prime bytes\n");
        fprintf(stderr, "  mask <hex>     - Count sequences matching hex mask\n\n");
        fprintf(stderr, "Examples:\n");
        fprintf(stderr, "  %s data.bin xor8\n", argv[0]);
        fprintf(stderr, "  %s data.bin xorodd\n", argv[0]);
        fprintf(stderr, "  %s data.bin mask 0x0F\n", argv[0]);
        fprintf(stderr, "  %s data.bin mask FF00FF00\n", argv[0]);
        return 1;
    }

    const char *filepath = argv[1];
    const char *mode = argv[2];

    printf("File: %s\n", filepath);
    printf("Mode: %s\n\n", mode);

    if (strcmp(mode, "xor8") == 0) {
        return mode_xor8(filepath);
    }
    else if (strcmp(mode, "xorodd") == 0) {
        return mode_xorodd(filepath);
    }
    else if (strcmp(mode, "mask") == 0) {
        if (argc < 4) {
            fprintf(stderr, "Error: mask mode requires hex mask parameter\n");
            fprintf(stderr, "Example: %s %s mask 0xFF\n", argv[0], filepath);
            return 1;
        }

        uint32_t mask;
        if (sscanf(argv[3], "%x", &mask) != 1 && sscanf(argv[3], "0x%x", &mask) != 1) {
            fprintf(stderr, "Error: Invalid hex mask '%s'\n", argv[3]);
            fprintf(stderr, "Use format: 0xFF or FF\n");
            return 1;
        }

        return mode_mask(filepath, mask);
    }
    else {
        fprintf(stderr, "Error: Unknown mode '%s'\n", mode);
        fprintf(stderr, "Available modes: xor8, xorodd, mask\n");
        return 1;
    }
    return 0;
}
