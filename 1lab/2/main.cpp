#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#define MAX_USERS 100
#define MAX_LOGIN_LEN 7
#define MAX_PIN 100000
#define USERS_FILE "users.dat"

typedef struct {
    char login[MAX_LOGIN_LEN];
    int pin;
    int max_commands;
} User;

typedef struct {
    User users[MAX_USERS];
    int count;
} UserDatabase;

void load_users(UserDatabase *db);
void save_users(UserDatabase *db);
int find_user(UserDatabase *db, const char *login);
int validate_login(const char *login);
int validate_datetime(int day, int month, int year, int hour, int min, int sec);
int is_leap_year(int year);
int register_user(UserDatabase *db);
int login_user(UserDatabase *db, User *current_user);
void show_menu();
void command_time();
void command_date();
void command_howmuch(const char *flag, const char *datetime);
void command_sanctions(UserDatabase *db, const char *username, int max_cmds);
void clear_input_buffer();
void trim_string(char *str);

int main() {
    UserDatabase db = {0};
    User current_user = {0};
    int logged_in = 0;
    int command_count = 0;

    load_users(&db);

    while (1) {
        if (!logged_in) {
            printf("\n1. Login\n");
            printf("2. Register\n");
            printf("3. Exit\n");
            printf("Choose option: ");

            int choice;
            if (scanf("%d", &choice) != 1) {
                clear_input_buffer();
                printf("Invalid input!\n");
                continue;
            }
            clear_input_buffer();

            if (choice == 1) {
                if (login_user(&db, &current_user)) {
                    logged_in = 1;
                    command_count = 0;
                    printf("\nWelcome, %s!\n", current_user.login);
                    if (current_user.max_commands > 0) {
                        printf("Note: You have a limit of %d commands per session.\n",
                               current_user.max_commands);
                    }
                }
            } else if (choice == 2) {
                if (register_user(&db)) {
                    save_users(&db);
                    printf("Registration successful! Please login.\n");
                }
            } else if (choice == 3) {
                printf("Goodbye!\n");
                break;
            } else {
                printf("Invalid option!\n");
            }
        } else {
            if (current_user.max_commands > 0 && command_count >= current_user.max_commands) {
                printf("\nCommand limit reached (%d commands). Session terminated.\n",
                       current_user.max_commands);
                logged_in = 0;
                continue;
            }

            printf("\n%s> ", current_user.login);

            char input[256];
            if (fgets(input, sizeof(input), stdin) == NULL) {
                break;
            }
            trim_string(input);

            if (strlen(input) == 0) {
                continue;
            }

            command_count++;

            char command[50], arg1[100], arg2[100];
            int args = sscanf(input, "%s %s %s", command, arg1, arg2);

            for (int i = 0; command[i]; i++) {
                command[i] = tolower(command[i]);
            }

            if (strcmp(command, "time") == 0) {
                command_time();
            } else if (strcmp(command, "date") == 0) {
                command_date();
            } else if (strcmp(command, "howmuch") == 0) {
                if (args < 3) {
                    printf("Usage: howmuch <flag> <datetime>\n");
                    printf("Flags: -s (seconds), -m (minutes), -h (hours), -y (years)\n");
                    printf("Datetime format: dd:MM:yyyy hh:mm:ss\n");
                } else {
                    char datetime[100];
                    strcpy(datetime, arg2);
                    char *rest = input + strlen(command) + strlen(arg1) + 2;
                    while (*rest == ' ') rest++;
                    strcpy(datetime, rest);
                    command_howmuch(arg1, datetime);
                }
            } else if (strcmp(command, "logout") == 0) {
                printf("Logging out...\n");
                logged_in = 0;
            } else if (strcmp(command, "sanctions") == 0) {
                if (args < 3) {
                    printf("Usage: sanctions <username> <max_commands>\n");
                } else {
                    int max_cmds = atoi(arg2);
                    command_sanctions(&db, arg1, max_cmds);
                    save_users(&db);
                }
            } else if (strcmp(command, "help") == 0) {
                show_menu();
            } else {
                printf("Unknown command: %s\n", command);
                printf("Type 'help' for available commands.\n");
            }
        }
    }

    return 0;
}

int is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int validate_datetime(int day, int month, int year, int hour, int min, int sec) {
    // Validate year (reasonable range)
    if (year < 1900 || year > 2100) {
        printf("Error: Year must be between 1900 and 2100\n");
        return 0;
    }

    if (month < 1 || month > 12) {
        printf("Error: Month must be between 1 and 12\n");
        return 0;
    }

    int days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (is_leap_year(year)) {
        days_in_month[1] = 29;
    }

    if (day < 1 || day > days_in_month[month - 1]) {
        printf("Error: Day must be between 1 and %d for month %d\n",
               days_in_month[month - 1], month);
        return 0;
    }

    if (hour < 0 || hour > 23) {
        printf("Error: Hour must be between 0 and 23\n");
        return 0;
    }

    if (min < 0 || min > 59) {
        printf("Error: Minute must be between 0 and 59\n");
        return 0;
    }

    if (sec < 0 || sec > 59) {
        printf("Error: Second must be between 0 and 59\n");
        return 0;
    }

    return 1;
}

void load_users(UserDatabase *db) {
    FILE *fp = fopen(USERS_FILE, "rb");
    if (fp == NULL) {
        db->count = 0;
        return;
    }

    fread(&db->count, sizeof(int), 1, fp);
    fread(db->users, sizeof(User), db->count, fp);
    fclose(fp);
}

void save_users(UserDatabase *db) {
    FILE *fp = fopen(USERS_FILE, "wb");
    if (fp == NULL) {
        perror("Error saving users");
        return;
    }

    fwrite(&db->count, sizeof(int), 1, fp);
    fwrite(db->users, sizeof(User), db->count, fp);
    fclose(fp);
}

int find_user(UserDatabase *db, const char *login) {
    for (int i = 0; i < db->count; i++) {
        if (strcmp(db->users[i].login, login) == 0) {
            return i;
        }
    }
    return -1;
}

int validate_login(const char *login) {
    int len = strlen(login);
    if (len == 0 || len >= MAX_LOGIN_LEN) {
        return 0;
    }

    for (int i = 0; i < len; i++) {
        if (!isalnum(login[i])) {
            return 0;
        }
    }
    return 1;
}

int register_user(UserDatabase *db) {
    if (db->count >= MAX_USERS) {
        printf("User database is full!\n");
        return 0;
    }

    char login[MAX_LOGIN_LEN];
    int pin;

    printf("\n=== REGISTRATION ===\n");
    printf("Login (max 6 alphanumeric chars): ");
    if (scanf("%6s", login) != 1) {
        clear_input_buffer();
        return 0;
    }
    clear_input_buffer();

    if (!validate_login(login)) {
        printf("Invalid login! Must be 1-6 alphanumeric characters.\n");
        return 0;
    }

    if (find_user(db, login) != -1) {
        printf("User already exists!\n");
        return 0;
    }

    printf("PIN (0-100000): ");
    if (scanf("%d", &pin) != 1 || pin < 0 || pin > MAX_PIN) {
        printf("Invalid PIN! Must be between 0 and 100000.\n");
        clear_input_buffer();
        return 0;
    }
    clear_input_buffer();

    strcpy(db->users[db->count].login, login);
    db->users[db->count].pin = pin;
    db->users[db->count].max_commands = 0;
    db->count++;

    return 1;
}

int login_user(UserDatabase *db, User *current_user) {
    char login[MAX_LOGIN_LEN];
    int pin;

    printf("\n=== LOGIN ===\n");
    printf("Login: ");
    if (scanf("%6s", login) != 1) {
        clear_input_buffer();
        return 0;
    }
    clear_input_buffer();

    printf("PIN: ");
    if (scanf("%d", &pin) != 1) {
        clear_input_buffer();
        printf("Invalid PIN!\n");
        return 0;
    }
    clear_input_buffer();

    int idx = find_user(db, login);
    if (idx == -1) {
        printf("User not found!\n");
        return 0;
    }

    if (db->users[idx].pin != pin) {
        printf("Incorrect PIN!\n");
        return 0;
    }

    *current_user = db->users[idx];
    return 1;
}

void show_menu() {
    printf("\nAvailable commands:\n");
    printf("  time                           - Show current time\n");
    printf("  date                           - Show current date\n");
    printf("  howmuch <flag> <datetime>      - Calculate time difference\n");
    printf("                                   Flags: -s, -m, -h, -y\n");
    printf("                                   Format: dd:MM:yyyy hh:mm:ss\n");
    printf("  sanctions <username> <max>     - Set command limit for user\n");
    printf("  logout                         - Logout\n");
    printf("  help                           - Show this menu\n");
}

void command_time() {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    printf("%02d:%02d:%02d\n", t->tm_hour, t->tm_min, t->tm_sec);
}

void command_date() {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    printf("%02d:%02d:%04d\n", t->tm_mday, t->tm_mon + 1, t->tm_year + 1900);
}

void command_howmuch(const char *flag, const char *datetime) {
    struct tm target_time = {0};
    int day, month, year, hour, min, sec;

    if (sscanf(datetime, "%d:%d:%d %d:%d:%d", &day, &month, &year, &hour, &min, &sec) != 6) {
        printf("Invalid datetime format! Use: dd:MM:yyyy hh:mm:ss\n");
        printf("Example: 15:01:2025 14:30:00\n");
        return;
    }

    if (!validate_datetime(day, month, year, hour, min, sec)) {
        return;
    }

    target_time.tm_mday = day;
    target_time.tm_mon = month - 1;
    target_time.tm_year = year - 1900;
    target_time.tm_hour = hour;
    target_time.tm_min = min;
    target_time.tm_sec = sec;
    target_time.tm_isdst = -1;

    time_t target = mktime(&target_time);
    time_t now = time(NULL);

    if (target == -1) {
        printf("Invalid date/time! Unable to convert to timestamp.\n");
        return;
    }

    double diff = difftime(now, target);
    if (diff < 0) {
        printf("Warning: The specified date is in the future!\n");
        printf("Showing time until that date:\n");
        diff = -diff;
    }

    // Output based on flag
    if (strcmp(flag, "-s") == 0) {
        printf("%.0f seconds\n", diff);
    } else if (strcmp(flag, "-m") == 0) {
        printf("%.2f minutes\n", diff / 60.0);
    } else if (strcmp(flag, "-h") == 0) {
        printf("%.2f hours\n", diff / 3600.0);
    } else if (strcmp(flag, "-y") == 0) {
        printf("%.4f years\n", diff / (365.25 * 24 * 3600));
    } else {
        printf("Invalid flag! Use: -s, -m, -h, or -y\n");
    }
}

void command_sanctions(UserDatabase *db, const char *username, int max_cmds) {
    int confirmation;
    printf("Enter confirmation code to apply sanctions: ");
    if (scanf("%d", &confirmation) != 1) {
        clear_input_buffer();
        printf("Invalid input!\n");
        return;
    }
    clear_input_buffer();

    if (confirmation != 52) {
        printf("Incorrect confirmation code! Sanctions not applied.\n");
        return;
    }

    int idx = find_user(db, username);
    if (idx == -1) {
        printf("User '%s' not found!\n", username);
        return;
    }

    db->users[idx].max_commands = max_cmds;
    printf("Sanctions applied: user '%s' limited to %d commands per session.\n",
           username, max_cmds);
}

void clear_input_buffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void trim_string(char *str) {
    char *end;
    while (isspace((unsigned char)*str)) str++;

    if (*str == 0) return;

    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;

    end[1] = '\0';
}