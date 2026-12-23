# SWYNEX Calculate Invoice Totals (Inventory Billing CLI)

C Programming Internship (Curriculum V2, Task 01): simulated Inventory Billing CLI that reads typed inventory records from CSV and calculates invoice totals strictly in integer cents.

All input records in this repository are **synthetic practice data**. No real customer records, passwords, API keys, or personal information are stored here.

## Files

- `invoice_cli.c`: Portable ISO C11 program using integer cents (`long long`) only.
- `practice-data.csv`: Supplied practice input (24 synthetic rows, 5 columns).
- `mock-input.json`: Supplied JSON copy of the same 24 synthetic rows (verified row-by-row against `practice-data.csv`).
- `data-dictionary.csv`: Supplied field reference (`item_id`, `name`, `quantity`, `unit_price`, `stock`).
- `validation-template.csv`: Blank template supplied with the task.
- `validation-results.csv`: Filled test results covering 5 validation cases (`T01` to `T05`).
- `synthetic-empty.csv`: Clearly labeled synthetic header-only CSV (0 data rows) for `T02`.
- `synthetic-invalid.csv`: Clearly labeled synthetic CSV with blank, negative, decimal, zero, and text values for `T04`.
- `synthetic-normal.csv`: Clearly labeled synthetic 2-row CSV where all rows meet stock limits for `T05`.
- `sample-output.txt`: Real terminal output captured from GCC 12.2.0 for `T01` through `T05`.
- `invoice-summary.png`: Visual breakdown of `practice-data.csv` line totals (billable vs over-stock).
- `.gitignore`: Keeps compiled binaries (`invoice_cli`, `invoice_cli.exe`) out of Git.

## Tools Used

- Language: C (ISO C11 standard library only: `stdio.h`, `stdlib.h`, `string.h`, `ctype.h`, `errno.h`, `limits.h`)
- Compiler tested: GCC 12.2.0 (Debian Linux)
- Compile flags: `-std=c11 -Wall -Wextra -Werror -pedantic` (zero warnings)

## Original-to-Output Workflow

1. Read `data-dictionary.csv`, `practice-data.csv`, and `mock-input.json` (confirmed CSV and JSON match identically on all 24 rows).
2. Validate the CSV header line matches `item_id,name,quantity,unit_price,stock`.
3. Parse each row strictly: keep `item_id` and `name` as non-empty text, parse `quantity`, `unit_price`, and `stock` with `strtoll()` instead of `atoi()` so invalid text never turns into `0`.
4. Reject rows with missing fields, wrong column counts, negative numbers, zero quantity, decimals, text in numeric fields, or overflow. Print each error line and reason to `stderr`.
5. Check stock constraint (`quantity > stock`). Flag those rows as `OVER_STOCK` and hold them out of the billable subtotal, while still printing the raw all-valid total for transparency.
6. Calculate all line totals and running totals in `long long` integer cents, then format whole units and cents with `/ 100` and `% 100` (zero `float` or `double` math).

## How to Compile and Run

Linux / macOS:
```bash
gcc -std=c11 -Wall -Wextra -Werror -pedantic -o invoice_cli invoice_cli.c
./invoice_cli practice-data.csv
```

Windows (MinGW / GCC in VS Code terminal):
```bash
gcc -std=c11 -Wall -Wextra -Werror -pedantic -o invoice_cli.exe invoice_cli.c
.\invoice_cli.exe practice-data.csv
```

To run the other validation cases:
```bash
./invoice_cli synthetic-empty.csv
./invoice_cli does-not-exist.csv
./invoice_cli synthetic-invalid.csv
./invoice_cli synthetic-normal.csv
```

Exit codes:
- `0`: All rows had valid types and passed parsing (stock alerts may still print).
- `1`: File error (cannot open file, empty file, header-only file, or wrong header).
- `2`: Data error (one or more rows failed field, type, constraint, or overflow checks).

## Key Results on `practice-data.csv`

- Data rows read: 24 (rejected: 0)
- Billable rows (`quantity <= stock`): 17 rows (87 units) = **23361 cents (233.61 units)**
- Over-stock rows (`quantity > stock`): 7 rows (`ITEM-0002`, `ITEM-0004`, `ITEM-0011`, `ITEM-0012`, `ITEM-0016` with `stock = 0`, `ITEM-0019`, `ITEM-0020`) = **15349 cents (153.49 units)**
- Raw requested total across all 24 valid-typed rows: **38710 cents (387.10 units, 142 qty)**

## Assumptions and Decisions

1. **`unit_price` unit:** `data-dictionary.csv` shows `105` with no currency unit. The task brief requires integer cents, so `unit_price` is treated as integer cents (`100` cents = `1.00` unit) with no currency symbol assumed.
2. **Stock constraint:** `practice-data.csv` has 7 rows where `quantity > stock`. Rather than silently billing unavailable stock or dropping those rows, the program marks them `OVER_STOCK`, excludes them from the billable subtotal, and prints both subtotals and the combined raw total.
3. **Zero quantity vs zero stock:** `quantity` must be `>= 1` (an invoice line for 0 items is rejected). `stock` and `unit_price` allow `0` (for example, `ITEM-0016` has `stock = 0`).
4. **No silent defaults:** Blank or malformed values are never replaced with `0`. They print a line-numbered error to `stderr` and return exit code `2`.

## Limitations

- Reads simple unquoted CSV only (quoted fields containing commas are not supported).
- Does not parse `mock-input.json` directly in C because the ISO C11 standard library has no built-in JSON parser; `mock-input.json` was checked against `practice-data.csv` externally and matched all 24 rows.
- Max line length is 511 characters (`MAX_LINE_LEN 512`), `item_id` holds up to 63 characters, and `name` holds up to 127 characters.
- No tax, discount, or currency-conversion rules are applied because none appear in the task brief or data dictionary.
- Tested on GCC 12.2.0 (Linux); re-run on Windows GCC/MinGW locally if you plan to add a Windows terminal screenshot.

## Validation Summary

See `validation-results.csv` and `sample-output.txt` for full expected vs observed output.

| Test ID | Scenario | Exit Code | Status |
|---|---|---|---|
| T01 | Supplied `practice-data.csv` (24 rows, 7 over-stock) | 0 | PASS |
| T02 | `synthetic-empty.csv` (header only, 0 rows) | 1 | PASS |
| T03 | Missing file (`does-not-exist.csv`) | 1 | PASS |
| T04 | `synthetic-invalid.csv` (blank, negative, decimal, zero, text) | 2 | PASS |
| T05 | `synthetic-normal.csv` (2 clean rows, all within stock) | 0 | PASS |
