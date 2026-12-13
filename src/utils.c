/*
 * utils.c - Safe console input with validation, and string helpers.
 * Every read function loops until the user types something valid.
 */
#include "warehouse.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static void handleEndOfInput(void)
{
    printf("\n\n[Input closed] All changes were already saved. Goodbye.\n");
    exit(0);
}

void trim(char *s)
{
    char *start = s;
    size_t len;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
}

void readLine(const char *prompt, char *buf, int size)
{
    size_t len;
    if (prompt) printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, size, stdin) == NULL) handleEndOfInput();
    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        int ch; /* line too long: discard the rest */
        while ((ch = getchar()) != '\n' && ch != EOF) { }
    }
    /* ignore a UTF-8 byte-order mark some terminals send on piped input */
    if ((unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
        memmove(buf, buf + 3, strlen(buf + 3) + 1);
    trim(buf);
}

/* Non-empty text without the '|' character (used as the file delimiter). */
void readText(const char *prompt, char *buf, int size)
{
    for (;;) {
        readLine(prompt, buf, size);
        if (buf[0] == '\0') {
            printf("  ! This field cannot be empty.\n");
        } else if (strchr(buf, '|') != NULL) {
            printf("  ! The character '|' is not allowed.\n");
        } else {
            return;
        }
    }
}

static int parseInt(const char *text, long *out)
{
    char *end;
    if (text[0] == '\0') return 0;
    *out = strtol(text, &end, 10);
    return *end == '\0';
}

int readInt(const char *prompt, int min, int max)
{
    char buf[64];
    long v;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (!parseInt(buf, &v)) {
            printf("  ! Please enter a whole number.\n");
        } else if (v < min || v > max) {
            printf("  ! Value must be between %d and %d.\n", min, max);
        } else {
            return (int)v;
        }
    }
}

/* Blank input returns the default value. */
int readIntDefault(const char *prompt, int min, int max, int def)
{
    char buf[64];
    long v;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (buf[0] == '\0') return def;
        if (!parseInt(buf, &v)) {
            printf("  ! Please enter a whole number (or press Enter to keep %d).\n", def);
        } else if (v < min || v > max) {
            printf("  ! Value must be between %d and %d.\n", min, max);
        } else {
            return (int)v;
        }
    }
}

static int parseDouble(const char *text, double *out)
{
    char *end;
    if (text[0] == '\0') return 0;
    *out = strtod(text, &end);
    return *end == '\0';
}

double readDouble(const char *prompt, double min, double max)
{
    char buf[64];
    double v;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (!parseDouble(buf, &v)) {
            printf("  ! Please enter a number.\n");
        } else if (v < min || v > max) {
            printf("  ! Value must be between %.2f and %.2f.\n", min, max);
        } else {
            return v;
        }
    }
}

double readDoubleDefault(const char *prompt, double min, double max, double def)
{
    char buf[64];
    double v;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (buf[0] == '\0') return def;
        if (!parseDouble(buf, &v)) {
            printf("  ! Please enter a number (or press Enter to keep %.2f).\n", def);
        } else if (v < min || v > max) {
            printf("  ! Value must be between %.2f and %.2f.\n", min, max);
        } else {
            return v;
        }
    }
}

Date readDate(const char *prompt)
{
    char buf[64];
    Date d;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (parseDate(buf, &d)) return d;
        printf("  ! Invalid date '%s'. Use DD-MM-YYYY with a real calendar date "
               "(e.g. 28-02-2026; 30-02-2026 is invalid).\n", buf);
    }
}

Date readDateDefault(const char *prompt, Date def)
{
    char buf[64];
    Date d;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (buf[0] == '\0') return def;
        if (parseDate(buf, &d)) return d;
        printf("  ! Invalid date '%s'. Use DD-MM-YYYY (or press Enter for the default).\n", buf);
    }
}

int readYesNo(const char *prompt)
{
    char buf[16];
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        if (buf[0] == 'y' || buf[0] == 'Y') return 1;
        if (buf[0] == 'n' || buf[0] == 'N') return 0;
        printf("  ! Please answer y or n.\n");
    }
}

int compareIgnoreCase(const char *a, const char *b)
{
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

int containsIgnoreCase(const char *haystack, const char *needle)
{
    size_t i, j, hLen = strlen(haystack), nLen = strlen(needle);
    if (nLen == 0) return 1;
    for (i = 0; i + nLen <= hLen; i++) {
        for (j = 0; j < nLen; j++) {
            if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j]))
                break;
        }
        if (j == nLen) return 1;
    }
    return 0;
}

void printLine(char c, int n)
{
    int i;
    for (i = 0; i < n; i++) putchar(c);
    putchar('\n');
}

void printTitle(const char *title)
{
    printf("\n");
    printLine('=', 96);
    printf("  %s\n", title);
    printLine('=', 96);
}

void pauseScreen(void)
{
    char buf[8];
    readLine("\nPress Enter to continue...", buf, sizeof buf);
}
