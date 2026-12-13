/*
 * date.c - Date validation, comparison and arithmetic.
 * Dates are stored as a nested Date structure {day, month, year}.
 */
#include "warehouse.h"
#include <time.h>
#include <string.h>

int isLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int daysInMonth(int month, int year)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && isLeapYear(year)) return 29;
    return days[month - 1];
}

int isValidDate(Date d)
{
    if (d.year < 1900 || d.year > 2200) return 0;
    if (d.month < 1 || d.month > 12) return 0;
    if (d.day < 1 || d.day > daysInMonth(d.month, d.year)) return 0;
    return 1;
}

/* Returns negative if a < b, 0 if equal, positive if a > b. */
int compareDates(Date a, Date b)
{
    if (a.year != b.year)   return a.year - b.year;
    if (a.month != b.month) return a.month - b.month;
    return a.day - b.day;
}

/* Number of days since 01-01-1900 (day 0). */
long dateToDays(Date d)
{
    long days = 0;
    int y, m;
    for (y = 1900; y < d.year; y++)
        days += isLeapYear(y) ? 366 : 365;
    for (m = 1; m < d.month; m++)
        days += daysInMonth(m, d.year);
    return days + d.day - 1;
}

Date daysToDate(long days)
{
    Date d;
    int yearLen, monthLen;
    d.year = 1900;
    d.month = 1;
    if (days < 0) days = 0;
    for (;;) {
        yearLen = isLeapYear(d.year) ? 366 : 365;
        if (days < yearLen) break;
        days -= yearLen;
        d.year++;
    }
    for (;;) {
        monthLen = daysInMonth(d.month, d.year);
        if (days < monthLen) break;
        days -= monthLen;
        d.month++;
    }
    d.day = (int)days + 1;
    return d;
}

Date addDays(Date d, int n)
{
    return daysToDate(dateToDays(d) + n);
}

int daysBetween(Date from, Date to)
{
    return (int)(dateToDays(to) - dateToDays(from));
}

Date getSystemDate(void)
{
    Date d;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    d.day = t->tm_mday;
    d.month = t->tm_mon + 1;
    d.year = t->tm_year + 1900;
    return d;
}

/* Accepts DD-MM-YYYY or DD/MM/YYYY. Returns 1 on a valid calendar date. */
int parseDate(const char *text, Date *out)
{
    Date d;
    char sep1, sep2, extra;
    int fields = sscanf(text, "%d%c%d%c%d %c", &d.day, &sep1, &d.month, &sep2, &d.year, &extra);
    if (fields != 5) return 0;
    if (!((sep1 == '-' && sep2 == '-') || (sep1 == '/' && sep2 == '/'))) return 0;
    if (!isValidDate(d)) return 0;
    *out = d;
    return 1;
}

void formatDate(Date d, char *buf)
{
    sprintf(buf, "%02d-%02d-%04d", d.day, d.month, d.year);
}
