/*
 * SWYNEX Technologies - C Programming Internship
 * Task 01: Calculate invoice totals (Inventory billing CLI - simulated)
 *
 * Rules followed:
 *   - Uses ISO C11 standard library only (portable on Windows, Linux, macOS).
 *   - Calculates all money in integer cents (long long) with zero float/double math.
 *   - Preserves item_id as text and keeps all 5 documented fields:
 *     item_id, name, quantity, unit_price, stock
 *   - Never silently replaces missing or invalid values with 0.
 *   - Checks integer overflow before multiplying or adding.
 *   - Flags rows where quantity > stock as OVER_STOCK and excludes them from
 *     the billable subtotal while still showing the full raw requested total.
 *
 * Compile:
 *   gcc -std=c11 -Wall -Wextra -Werror -pedantic -o invoice_cli invoice_cli.c
 *
 * Run:
 *   ./invoice_cli                     (reads practice-data.csv by default)
 *   ./invoice_cli path/to/file.csv    (reads a custom CSV file)
 *
 * Exit codes:
 *   0 = Success (all rows valid-typed; stock alerts are still printed)
 *   1 = File error (cannot open file, empty file, or bad CSV header)
 *   2 = Data error (one or more rows had missing fields, bad types, or invalid numbers)
 */

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 512
#define EXPECTED_FIELDS 5
#define EXPECTED_HEADER "item_id,name,quantity,unit_price,stock"

typedef struct {
    char item_id[64];
    char name[128];
    long long quantity;
    long long unit_price_cents;
    long long stock;
    long long line_total_cents;
    int over_stock;
} InvoiceRow;

static char *trim(char *s) {
    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
    return s;
}

static int strip_eol(char *line) {
    size_t len = strlen(line);
    if (len == 0) {
        return 1;
    }
    int found_nl = (line[len - 1] == '\n');
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[--len] = '\0';
    }
    return found_nl;
}

/* Format integer cents as "whole.cc" using integer division and modulo only. */
static void format_cents(long long cents, char *buf, size_t buf_size) {
    long long whole = cents / 100;
    long long rem = cents % 100;
    if (rem < 0) {
        rem = -rem;
    }
    snprintf(buf, buf_size, "%lld.%02lld", whole, rem);
}

/* Strict non-negative integer parser (rejects blanks, negatives, decimals, text). */
static int parse_strict_ll(const char *text, long long *out, int allow_zero, const char **err) {
    if (text == NULL || text[0] == '\0') {
        *err = "missing numeric value";
        return 0;
    }
    if (text[0] == '-') {
        *err = "negative value is not allowed";
        return 0;
    }

    const char *p = text;
    if (*p == '+') {
        p++;
        if (*p == '\0') {
            *err = "invalid numeric value";
            return 0;
        }
    }

    for (const char *c = p; *c != '\0'; c++) {
        if (!isdigit((unsigned char)*c)) {
            *err = "not a pure integer (decimals or letters rejected)";
            return 0;
        }
    }

    errno = 0;
    char *end = NULL;
    long long val = strtoll(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0') {
        *err = "integer out of range";
        return 0;
    }
    if (!allow_zero && val <= 0) {
        *err = "value must be greater than zero";
        return 0;
    }
    *out = val;
    return 1;
}

/* Split a simple unquoted CSV line into exactly 5 fields. */
static int split_csv_line(char *line, char *fields[EXPECTED_FIELDS], const char **err) {
    int count = 0;
    char *p = line;

    while (1) {
        if (count >= EXPECTED_FIELDS) {
            *err = "too many columns (expected 5)";
            return 0;
        }
        fields[count++] = p;
        char *comma = strchr(p, ',');
        if (comma == NULL) {
            break;
        }
        *comma = '\0';
        p = comma + 1;
    }

    if (count < EXPECTED_FIELDS) {
        *err = "too few columns (expected 5)";
        return 0;
    }
    return 1;
}

static int safe_add_ll(long long a, long long b, long long *out) {
    if (b > 0 && a > LLONG_MAX - b) {
        return 0;
    }
    *out = a + b;
    return 1;
}

static void print_report_header(const char *path) {
    printf("=============================================================================\n");
    printf("INVENTORY BILLING CLI - INVOICE TOTALS REPORT (INTEGER CENTS)\n");
    printf("Input file: %s\n", path);
    printf("Note: unit_price is treated as integer cents (100 cents = 1.00 unit).\n");
    printf("      No currency symbol is assumed because data-dictionary.csv omits it.\n");
    printf("=============================================================================\n\n");
    printf("%-10s | %-12s | %4s | %10s | %5s | %10s | %-10s\n",
           "ITEM_ID", "NAME", "QTY", "UNIT_CENTS", "STOCK", "LINE_CENTS", "STATUS");
    printf("-----------+--------------+------+------------+-------+------------+-----------\n");
}

int main(int argc, char *argv[]) {
    const char *path = (argc >= 2) ? argv[1] : "practice-data.csv";
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [csv_file]\n", argv[0]);
        return 1;
    }

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        fprintf(stderr, "ERROR: Cannot open input file '%s': %s\n", path, strerror(errno));
        return 1;
    }

    char line[MAX_LINE_LEN];
    int line_no = 0;

    if (fgets(line, sizeof(line), fp) == NULL) {
        fprintf(stderr, "ERROR: Input file '%s' is empty (0 bytes).\n", path);
        fclose(fp);
        return 1;
    }
    line_no++;

    int has_nl = strip_eol(line);
    if (!has_nl && !feof(fp)) {
        fprintf(stderr, "ERROR: Line %d exceeds max length (%d chars).\n", line_no, MAX_LINE_LEN - 1);
        fclose(fp);
        return 1;
    }

    char *hdr = trim(line);
    if ((unsigned char)hdr[0] == 0xEF &&
        (unsigned char)hdr[1] == 0xBB &&
        (unsigned char)hdr[2] == 0xBF) {
        hdr += 3;
    }

    if (hdr[0] == '\0') {
        fprintf(stderr, "ERROR: Input file '%s' starts with a blank header line.\n", path);
        fclose(fp);
        return 1;
    }

    if (strcmp(hdr, EXPECTED_HEADER) != 0) {
        fprintf(stderr, "ERROR: Unexpected CSV header on line 1.\n");
        fprintf(stderr, "  Expected: %s\n", EXPECTED_HEADER);
        fprintf(stderr, "  Found:    %s\n", hdr);
        fclose(fp);
        return 1;
    }

    int header_printed = 0;
    int data_rows = 0;
    int ok_rows = 0;
    int over_stock_rows = 0;
    int rejected_rows = 0;

    long long billable_cents = 0;
    long long held_back_cents = 0;
    long long raw_total_cents = 0;
    long long billable_units = 0;
    long long raw_units = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_no++;
        has_nl = strip_eol(line);
        if (!has_nl && !feof(fp)) {
            fprintf(stderr, "ROW ERROR [line %d]: Line exceeds max buffer (%d chars).\n",
                    line_no, MAX_LINE_LEN - 1);
            rejected_rows++;
            data_rows++;
            int ch;
            while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
                /* discard rest of overly long line */
            }
            continue;
        }

        char *clean = trim(line);
        if (clean[0] == '\0') {
            continue;
        }

        data_rows++;

        char *fields[EXPECTED_FIELDS];
        const char *err = NULL;
        if (!split_csv_line(clean, fields, &err)) {
            fprintf(stderr, "ROW ERROR [line %d]: %s.\n", line_no, err);
            rejected_rows++;
            continue;
        }

        for (int i = 0; i < EXPECTED_FIELDS; i++) {
            fields[i] = trim(fields[i]);
        }

        if (fields[0][0] == '\0') {
            fprintf(stderr, "ROW ERROR [line %d]: missing item_id.\n", line_no);
            rejected_rows++;
            continue;
        }
        if (fields[1][0] == '\0') {
            fprintf(stderr, "ROW ERROR [line %d] (%s): missing name.\n", line_no, fields[0]);
            rejected_rows++;
            continue;
        }

        InvoiceRow row;
        memset(&row, 0, sizeof(row));
        snprintf(row.item_id, sizeof(row.item_id), "%s", fields[0]);
        snprintf(row.name, sizeof(row.name), "%s", fields[1]);

        if (!parse_strict_ll(fields[2], &row.quantity, 0, &err)) {
            fprintf(stderr, "ROW ERROR [line %d] (%s): invalid quantity '%s' (%s).\n",
                    line_no, row.item_id, fields[2], err);
            rejected_rows++;
            continue;
        }
        if (!parse_strict_ll(fields[3], &row.unit_price_cents, 1, &err)) {
            fprintf(stderr, "ROW ERROR [line %d] (%s): invalid unit_price '%s' (%s).\n",
                    line_no, row.item_id, fields[3], err);
            rejected_rows++;
            continue;
        }
        if (!parse_strict_ll(fields[4], &row.stock, 1, &err)) {
            fprintf(stderr, "ROW ERROR [line %d] (%s): invalid stock '%s' (%s).\n",
                    line_no, row.item_id, fields[4], err);
            rejected_rows++;
            continue;
        }

        if (row.unit_price_cents > 0 && row.quantity > LLONG_MAX / row.unit_price_cents) {
            fprintf(stderr, "ROW ERROR [line %d] (%s): line total integer overflow.\n",
                    line_no, row.item_id);
            rejected_rows++;
            continue;
        }
        row.line_total_cents = row.quantity * row.unit_price_cents;
        row.over_stock = (row.quantity > row.stock);

        if (!safe_add_ll(raw_total_cents, row.line_total_cents, &raw_total_cents) ||
            !safe_add_ll(raw_units, row.quantity, &raw_units)) {
            fprintf(stderr, "ERROR: Running raw total overflow at line %d.\n", line_no);
            fclose(fp);
            return 2;
        }

        if (row.over_stock) {
            if (!safe_add_ll(held_back_cents, row.line_total_cents, &held_back_cents)) {
                fprintf(stderr, "ERROR: Running held-back total overflow at line %d.\n", line_no);
                fclose(fp);
                return 2;
            }
            over_stock_rows++;
        } else {
            if (!safe_add_ll(billable_cents, row.line_total_cents, &billable_cents) ||
                !safe_add_ll(billable_units, row.quantity, &billable_units)) {
                fprintf(stderr, "ERROR: Running billable total overflow at line %d.\n", line_no);
                fclose(fp);
                return 2;
            }
            ok_rows++;
        }

        if (!header_printed) {
            print_report_header(path);
            header_printed = 1;
        }

        printf("%-10s | %-12s | %4lld | %10lld | %5lld | %10lld | %-10s\n",
               row.item_id,
               row.name,
               row.quantity,
               row.unit_price_cents,
               row.stock,
               row.line_total_cents,
               row.over_stock ? "OVER_STOCK" : "OK");
    }

    fclose(fp);

    if (data_rows == 0) {
        fprintf(stderr, "ERROR: Input file '%s' has a header but 0 data rows.\n", path);
        return 1;
    }

    char bill_str[32], held_str[32], raw_str[32];
    format_cents(billable_cents, bill_str, sizeof(bill_str));
    format_cents(held_back_cents, held_str, sizeof(held_str));
    format_cents(raw_total_cents, raw_str, sizeof(raw_str));

    if (!header_printed) {
        print_report_header(path);
    }

    printf("\n-----------------------------------------------------------------------------\n");
    printf("SUMMARY\n");
    printf("  Data rows read        : %d\n", data_rows);
    printf("  Billable rows (OK)    : %d (units: %lld)\n", ok_rows, billable_units);
    printf("  Over-stock rows       : %d (quantity > stock, held back from billing)\n", over_stock_rows);
    printf("  Rejected rows (error) : %d\n", rejected_rows);
    printf("  Billable subtotal     : %lld cents (%s units)\n", billable_cents, bill_str);
    printf("  Held-back (over-stock): %lld cents (%s units)\n", held_back_cents, held_str);
    printf("  Raw all-valid total   : %lld cents (%s units, units qty: %lld)\n", raw_total_cents, raw_str, raw_units);
    printf("-----------------------------------------------------------------------------\n");

    if (over_stock_rows > 0) {
        printf("NOTE: %d row(s) exceeded available stock and were excluded from the\n", over_stock_rows);
        printf("      billable subtotal. Review those rows before finalizing an invoice.\n");
    }

    if (rejected_rows > 0) {
        fprintf(stderr, "FAILED: %d row(s) were rejected due to missing or invalid fields.\n",
                rejected_rows);
        return 2;
    }
    return 0;
}
