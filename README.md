# Smart Warehouse and Inventory Optimization System

**CSE 0613 111L — Structured Programming Lab · Project 8 · Autumn'26**

A menu-driven C console program that tracks products and batches, handles stock-in / stock-out (FEFO), monitors expiry, analyzes sales and recommends restocking quantities. Data is saved to text files and loaded again on restart.

A **web demo** of the same logic (JavaScript port, data saved in the browser) is in [`docs/index.html`](docs/index.html) and is published with GitHub Pages.

---

## Features

| Area | What it does |
|---|---|
| **Products** | Register (ID, name, category, unit price, supplier, reorder level, lead time), update, delete, list categories |
| **Stock** | Stock-in creates a batch (quantity, expiry date, received date). Stock-out consumes batches **earliest-expiry-first (FEFO)** and **rejects** quantities beyond available stock |
| **Alerts** | Low-stock list (stock < reorder level), near-expiry list (within *N* days), expired list (flagged, not sellable), dispose expired |
| **Sales** | Record each sale (product, quantity, date) in a sales log; sale stock is consumed FEFO |
| **Search / sort** | Search by ID (binary search), name, category, supplier. Sort by stock quantity, price, nearest expiry or name (insertion sort, ascending/descending) |
| **Restocking** | Recommended order quantity from the documented formula below, with a step-by-step calculation view |
| **Reports** | Stock valuation, category summary, top-selling products, sales by period |
| **Advanced** | ABC classification, supplier summary, dead-stock detection, CSV export |
| **Persistence** | Auto-save after every change to `data/*.txt`; reloaded on start |

### Restocking formula

```
Avg daily sales  = units sold in the last 30 days / 30
Safety stock     = ceil(Avg daily sales x 3 days)
Recommended qty  = ceil(Avg daily sales x Lead time + Safety stock - Current stock)
                   (negative result -> 0, no order needed)
```

*Current stock* counts only non-expired batches. Example from the sample data: Fresh Milk sold 186 units in 30 days → 6.20/day; lead time 2 → 12.40; safety ⌈18.6⌉ = 19; stock 18 → 12.40 + 19 − 18 = 13.40 → **order 14**.

### ABC classification

Products are sorted by revenue. **A** = items that make up the first 80% of revenue, **B** = the next 15%, **C** = the rest (and items with no sales).

---

## Programming concepts used

- **Structures** including the nested `Date` structure inside `Batch` and `Sale` (`include/warehouse.h`)
- **Arrays of structures** — `products[]`, `batches[]`, `sales[]` inside the `Warehouse` struct
- **Searching** — binary search by ID (`findProductIndexById`), linear partial-match search
- **Sorting** — insertion sort (products, batches, sales) and selection sort (top sellers, ABC), all written by hand
- **Date comparison logic** — leap years, days-in-month validation, day arithmetic (`src/date.c`)
- **Pointers** — `Warehouse *` passed everywhere, arrays of `Product *`, function pointers for sort comparators
- **Validation** — every input re-prompts until valid (numbers, ranges, real calendar dates, future dates, expiry after receipt)
- **File I/O** — `data/products.txt`, `data/batches.txt`, `data/sales.txt`, plus CSV export to `export/`

## Project structure

```
include/warehouse.h   structures, constants, prototypes
src/main.c            menus
src/date.c            Date validation / comparison / arithmetic
src/utils.c           safe input + string helpers
src/product.c         Member 1 - product registration, categorization, search, sort
src/inventory.c       Member 2 - stock in/out (FEFO), expiry monitoring, validation
src/analytics.c       Member 3 - sales, restocking, reports, ABC, dead stock, CSV
src/storage.c         file persistence + sample data
docs/index.html       web demo (GitHub Pages)
```

## Build and run

Needs a C compiler (GCC / MinGW).

**VS Code:** open the folder, press `Ctrl+Shift+B` to build, then run task **Run warehouse** (Terminal → Run Task), or in the terminal:

```
gcc -Wall -Wextra -std=c99 -Iinclude src/main.c src/date.c src/utils.c src/product.c src/inventory.c src/analytics.c src/storage.c -o warehouse.exe
./warehouse.exe
```

With `make`: `make run` (on Windows: `mingw32-make run`).

On the first run the program creates **sample data** (8 products, 10 batches, 30 days of sales) relative to today's date, so every alert and report has something to show. Use *Data & Settings → Reload sample data* to reset, or *Set working date* to simulate another day.

## Demonstration scenarios

| Scenario | How to show it |
|---|---|
| Stock-out larger than available → rejected | Sales → Record sale → product 2, quantity 9999 |
| Expired batch flagged | Alerts → Expired list (Fresh Milk batch #1) |
| Low-stock alert triggered | Dashboard line, or Alerts → Low-stock list (Milk, Bread) |
| Restocking calculated from sample sales | Restocking → Step-by-step → product 1 |
| Invalid date handled | Inventory → Stock in → expiry `31-02-2027` → re-prompted |
| Data persists after restart | Register a product, exit (0), run again — it is still there |

## Team division

- **Member 1:** product registration, categorization and search — `product.c`
- **Member 2:** inventory transactions, expiry monitoring and stock validation — `inventory.c`
- **Member 3:** sales analytics, restocking recommendations and reporting — `analytics.c`
