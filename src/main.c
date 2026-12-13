/*
 * Smart Warehouse and Inventory Optimization System
 * CSE 0613 111L - Structured Programming Lab - Project 8
 *
 * main.c - menu-driven console interface.
 *
 * Build:  make      (or see README.md for the full gcc command)
 * Run  :  ./warehouse        (data is kept in the ./data folder)
 */
#include "warehouse.h"

static Warehouse warehouse; /* large struct: kept static, passed by pointer */

static void printDashboard(const Warehouse *w)
{
    char today[12];
    formatDate(w->today, today);
    printf("\n");
    printLine('=', 96);
    printf("   SMART WAREHOUSE & INVENTORY OPTIMIZATION SYSTEM\n");
    printLine('=', 96);
    printf("   Date: %s | Products: %d | Batches: %d | Sales logged: %d\n",
           today, w->productCount, w->batchCount, w->saleCount);
    printf("   ALERTS -> Low stock: %d | Near expiry (%dd): %d | Expired batches: %d\n",
           countLowStock(w), NEAR_EXPIRY_DAYS, countNearExpiry(w, NEAR_EXPIRY_DAYS),
           countExpiredBatches(w));
    printLine('-', 96);
}

static void productMenu(Warehouse *w)
{
    for (;;) {
        int c;
        printTitle("1. PRODUCT MANAGEMENT  (Member 1)");
        printf("  1. Register product\n  2. Update product\n  3. Delete product\n");
        printf("  4. List all products\n  5. List categories\n  6. Search / filter\n");
        printf("  7. Sort products\n  0. Back\n");
        c = readInt("Choice: ", 0, 7);
        switch (c) {
            case 1: registerProduct(w); break;
            case 2: updateProduct(w); break;
            case 3: deleteProduct(w); break;
            case 4: listProducts(w); break;
            case 5: listCategories(w); break;
            case 6: searchProductsMenu(w); break;
            case 7: sortProductsMenu(w); break;
            default: return;
        }
        pauseScreen();
    }
}

static void inventoryMenu(Warehouse *w)
{
    for (;;) {
        int c;
        printTitle("2. INVENTORY TRANSACTIONS  (Member 2)");
        printf("  1. Stock in (new batch)\n  2. Stock out (FEFO, non-sale)\n");
        printf("  3. View batches\n  4. Dispose expired batches\n  0. Back\n");
        c = readInt("Choice: ", 0, 4);
        switch (c) {
            case 1: stockIn(w); break;
            case 2: stockOutMenu(w); break;
            case 3: listBatches(w); break;
            case 4: disposeExpiredBatches(w); break;
            default: return;
        }
        pauseScreen();
    }
}

static void alertMenu(Warehouse *w)
{
    for (;;) {
        int c;
        printTitle("3. ALERTS & EXPIRY MONITORING  (Member 2)");
        printf("  1. Low-stock list\n  2. Near-expiry list (within N days)\n");
        printf("  3. Expired list\n  0. Back\n");
        c = readInt("Choice: ", 0, 3);
        switch (c) {
            case 1: lowStockAlert(w); break;
            case 2: nearExpiryAlert(w); break;
            case 3: expiredAlert(w); break;
            default: return;
        }
        pauseScreen();
    }
}

static void salesMenu(Warehouse *w)
{
    for (;;) {
        int c;
        printTitle("4. SALES  (Member 3)");
        printf("  1. Record sale\n  2. View sales log\n  0. Back\n");
        c = readInt("Choice: ", 0, 2);
        switch (c) {
            case 1: recordSale(w); break;
            case 2: viewSalesLog(w); break;
            default: return;
        }
        pauseScreen();
    }
}

static void restockMenu(Warehouse *w)
{
    for (;;) {
        int c;
        printTitle("5. RESTOCKING RECOMMENDATIONS  (Member 3)");
        printf("  1. Recommendations for all products\n  2. Step-by-step calculation for one product\n");
        printf("  0. Back\n");
        c = readInt("Choice: ", 0, 2);
        switch (c) {
            case 1: restockReport(w); break;
            case 2: restockExplain(w); break;
            default: return;
        }
        pauseScreen();
    }
}

static void reportMenu(Warehouse *w)
{
    for (;;) {
        int c;
        printTitle("6. REPORTS & ANALYTICS  (Member 3)");
        printf("  1. Stock valuation\n  2. Category summary\n  3. Top-selling products\n");
        printf("  4. Sales by period\n  5. ABC classification\n  6. Dead-stock detection\n");
        printf("  7. Supplier summary\n  0. Back\n");
        c = readInt("Choice: ", 0, 7);
        switch (c) {
            case 1: stockValuationReport(w); break;
            case 2: categorySummaryReport(w); break;
            case 3: topSellingReport(w); break;
            case 4: salesByPeriodReport(w); break;
            case 5: abcClassificationReport(w); break;
            case 6: deadStockReport(w); break;
            case 7: supplierReport(w); break;
            default: return;
        }
        pauseScreen();
    }
}

static void dataMenu(Warehouse *w)
{
    for (;;) {
        int c;
        char buf[12];
        printTitle("7. DATA & SETTINGS");
        formatDate(w->today, buf);
        printf("  Working date: %s\n\n", buf);
        printf("  1. Save now\n  2. Export CSV files\n  3. Set working date (simulate a future/past day)\n");
        printf("  4. Reset working date to system date\n  5. Reload sample data (overwrites current data)\n");
        printf("  0. Back\n");
        c = readInt("Choice: ", 0, 5);
        switch (c) {
            case 1:
                if (saveAll(w)) printf("  Saved to %s/\n", DATA_DIR);
                break;
            case 2: exportCSV(w); break;
            case 3:
                w->today = readDate("New working date DD-MM-YYYY: ");
                formatDate(w->today, buf);
                printf("  Working date set to %s (not saved; restart uses system date).\n", buf);
                break;
            case 4:
                w->today = getSystemDate();
                printf("  Working date reset.\n");
                break;
            case 5:
                if (readYesNo("This replaces ALL current data. Continue? (y/n): ")) {
                    w->today = getSystemDate();
                    generateSampleData(w);
                    saveAll(w);
                    printf("  Sample data loaded and saved.\n");
                }
                break;
            default: return;
        }
        pauseScreen();
    }
}

int main(void)
{
    Warehouse *w = &warehouse;
    w->today = getSystemDate();

    if (!loadAll(w)) {
        generateSampleData(w);
        saveAll(w);
        printf("\n  First run: sample data created in '%s/' so every feature can be demonstrated.\n", DATA_DIR);
    } else {
        printf("\n  Data loaded from '%s/' (%d products, %d batches, %d sales).\n",
               DATA_DIR, w->productCount, w->batchCount, w->saleCount);
    }

    for (;;) {
        int choice;
        printDashboard(w);
        printf("   1. Product Management        (register, update, delete, search, sort)\n");
        printf("   2. Inventory Transactions    (stock in / stock out FEFO, batches)\n");
        printf("   3. Alerts & Expiry           (low stock, near expiry, expired)\n");
        printf("   4. Sales                     (record sale, sales log)\n");
        printf("   5. Restocking Recommendations\n");
        printf("   6. Reports & Analytics       (valuation, category, top sellers, period, ABC, dead stock)\n");
        printf("   7. Data & Settings           (save, CSV export, working date, sample data)\n");
        printf("   0. Save & Exit\n");
        choice = readInt("\nChoice: ", 0, 7);
        switch (choice) {
            case 1: productMenu(w); break;
            case 2: inventoryMenu(w); break;
            case 3: alertMenu(w); break;
            case 4: salesMenu(w); break;
            case 5: restockMenu(w); break;
            case 6: reportMenu(w); break;
            case 7: dataMenu(w); break;
            default:
                saveAll(w);
                printf("\n  Data saved. Goodbye!\n");
                return 0;
        }
    }
}
