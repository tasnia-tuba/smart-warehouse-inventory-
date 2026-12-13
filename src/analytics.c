/*
 * analytics.c - MEMBER 3: sales analytics, restocking recommendations and
 * reporting.
 *
 * RESTOCKING FORMULA (documented)
 *   Average daily sales  = units sold in the last 30 days / 30
 *   Safety stock         = ceil(Average daily sales x SAFETY_DAYS)   (3 days)
 *   Recommended quantity = ceil(Average daily sales x Lead time
 *                               + Safety stock - Current stock)
 *   A negative result means there is enough stock -> recommend 0.
 */
#include "warehouse.h"
#include <string.h>
#include <limits.h>

/* ceiling for non-negative values without needing math.h */
static int ceilPositive(double x)
{
    int i = (int)x;
    return (x > (double)i) ? i + 1 : i;
}

/* ---------------------------------------------------------------- */
/* Sales                                                             */
/* ---------------------------------------------------------------- */
void recordSale(Warehouse *w)
{
    Sale s;
    Product *p;
    char todayBuf[12], prompt[80];
    int available;

    printTitle("RECORD SALE");
    if (w->saleCount >= MAX_SALES) {
        printf("  ! Sales log is full (%d).\n", MAX_SALES);
        return;
    }
    s.productId = readInt("Product ID: ", 1, INT_MAX);
    p = findProductById(w, s.productId);
    if (p == NULL) {
        printf("  ! No product with ID %d.\n", s.productId);
        return;
    }
    available = getCurrentStock(w, s.productId);
    printf("  Product: %s | price %.2f | available stock %d\n", p->name, p->unitPrice, available);
    s.quantity = readInt("Quantity sold: ", 1, 1000000);

    formatDate(w->today, todayBuf);
    sprintf(prompt, "Sale date DD-MM-YYYY [%s]: ", todayBuf);
    for (;;) {
        s.date = readDateDefault(prompt, w->today);
        if (compareDates(s.date, w->today) > 0)
            printf("  ! Sale date cannot be in the future.\n");
        else
            break;
    }

    if (!consumeStockFEFO(w, s.productId, s.quantity)) {
        printf("\n  REJECTED: requested %d but only %d unit(s) of non-expired stock available.\n",
               s.quantity, available);
        return;
    }
    s.unitPrice = p->unitPrice;
    s.saleId = w->nextSaleId++;
    w->sales[w->saleCount++] = s;
    saveAll(w);
    printf("\n  Sale #%d recorded: %d x %s = %.2f. Remaining stock: %d\n",
           s.saleId, s.quantity, p->name, s.quantity * s.unitPrice, getCurrentStock(w, s.productId));
    if (getCurrentStock(w, s.productId) < p->reorderLevel)
        printf("  ** LOW-STOCK ALERT: %s is now below its reorder level (%d). **\n",
               p->name, p->reorderLevel);
}

/* insertion sort of sale pointers by date (oldest first) */
static void sortSalesByDate(const Sale **arr, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        const Sale *key = arr[i];
        j = i - 1;
        while (j >= 0 && compareDates(arr[j]->date, key->date) > 0) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

static void printSaleHeader(void)
{
    printf("%-7s %-11s %-5s %-24s %8s %10s %12s\n",
           "Sale", "Date", "PID", "Product", "Qty", "Price", "Amount");
    printLine('-', 84);
}

static void printSaleRow(const Warehouse *w, const Sale *s)
{
    char d[12];
    formatDate(s->date, d);
    printf("#%-6d %-11s %-5d %-24.24s %8d %10.2f %12.2f\n", s->saleId, d, s->productId,
           getProductName(w, s->productId), s->quantity, s->unitPrice, s->quantity * s->unitPrice);
}

void viewSalesLog(const Warehouse *w)
{
    static const Sale *ptrs[MAX_SALES];
    int i, show, start, units = 0;
    double revenue = 0.0;

    printTitle("SALES LOG");
    if (w->saleCount == 0) {
        printf("  No sales recorded yet.\n");
        return;
    }
    show = readIntDefault("How many most recent sales to show? [20]: ", 1, MAX_SALES, 20);
    for (i = 0; i < w->saleCount; i++) ptrs[i] = &w->sales[i];
    sortSalesByDate(ptrs, w->saleCount);
    start = (w->saleCount > show) ? w->saleCount - show : 0;
    printSaleHeader();
    for (i = start; i < w->saleCount; i++) {
        printSaleRow(w, ptrs[i]);
        units += ptrs[i]->quantity;
        revenue += ptrs[i]->quantity * ptrs[i]->unitPrice;
    }
    printLine('-', 84);
    printf("  Showing %d of %d sale(s): %d unit(s), revenue %.2f\n",
           w->saleCount - start, w->saleCount, units, revenue);
}

/* ---------------------------------------------------------------- */
/* Restocking                                                        */
/* ---------------------------------------------------------------- */
double averageDailySales(const Warehouse *w, int productId, int windowDays)
{
    int i, units = 0;
    for (i = 0; i < w->saleCount; i++) {
        const Sale *s = &w->sales[i];
        int age = daysBetween(s->date, w->today); /* 0 = today */
        if (s->productId == productId && age >= 0 && age < windowDays) units += s->quantity;
    }
    return (double)units / windowDays;
}

int recommendedOrderQty(const Warehouse *w, const Product *p, double *avgOut, int *safetyOut)
{
    double avg = averageDailySales(w, p->id, SALES_WINDOW_DAYS);
    int safety = ceilPositive(avg * SAFETY_DAYS);
    int stock = getCurrentStock(w, p->id);
    double raw = avg * p->leadTimeDays + safety - stock;
    if (avgOut) *avgOut = avg;
    if (safetyOut) *safetyOut = safety;
    return (raw <= 0) ? 0 : ceilPositive(raw);
}

static void printFormula(void)
{
    printf("  Formula: Recommended = Avg daily sales x Lead time + Safety stock - Current stock\n");
    printf("           Avg daily sales = units sold in last %d days / %d\n", SALES_WINDOW_DAYS, SALES_WINDOW_DAYS);
    printf("           Safety stock    = ceil(Avg daily sales x %d days)\n", SAFETY_DAYS);
    printf("           Result rounded up; a negative result means no order is needed (0).\n\n");
}

void restockReport(const Warehouse *w)
{
    int i, toOrder = 0;
    double cost = 0.0;
    printTitle("RESTOCKING RECOMMENDATIONS");
    printFormula();
    printf("%-5s %-22s %7s %9s %5s %7s %8s %10s %-8s\n",
           "ID", "Name", "Stock", "Avg/day", "Lead", "Safety", "Reorder", "Recommend", "Status");
    printLine('-', 96);
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        double avg;
        int safety, stock = getCurrentStock(w, p->id);
        int rec = recommendedOrderQty(w, p, &avg, &safety);
        const char *status = "OK";
        if (rec > 0) status = "ORDER";
        else if (stock < p->reorderLevel) status = "LOW*";
        printf("%-5d %-22.22s %7d %9.2f %5d %7d %8d %10d %-8s\n",
               p->id, p->name, stock, avg, p->leadTimeDays, safety, p->reorderLevel, rec, status);
        if (rec > 0) {
            toOrder++;
            cost += rec * p->unitPrice;
        }
    }
    printLine('-', 96);
    printf("  %d product(s) to order, estimated cost %.2f\n", toOrder, cost);
    printf("  LOW* = below reorder level but no recent sales, review manually.\n");
}

void restockExplain(Warehouse *w)
{
    const Product *p;
    double avg;
    int safety, rec, stock, id, i, units = 0;

    printTitle("RESTOCKING - STEP-BY-STEP CALCULATION");
    id = readInt("Product ID: ", 1, INT_MAX);
    p = findProductById(w, id);
    if (p == NULL) {
        printf("  ! No product with ID %d.\n", id);
        return;
    }
    for (i = 0; i < w->saleCount; i++) {
        int age = daysBetween(w->sales[i].date, w->today);
        if (w->sales[i].productId == id && age >= 0 && age < SALES_WINDOW_DAYS)
            units += w->sales[i].quantity;
    }
    rec = recommendedOrderQty(w, p, &avg, &safety);
    stock = getCurrentStock(w, id);
    printf("  Product              : %s (ID %d)\n", p->name, p->id);
    printf("  Units sold (last %dd): %d\n", SALES_WINDOW_DAYS, units);
    printf("  Avg daily sales      : %d / %d = %.2f units/day\n", units, SALES_WINDOW_DAYS, avg);
    printf("  Lead time            : %d day(s)\n", p->leadTimeDays);
    printf("  Demand in lead time  : %.2f x %d = %.2f\n", avg, p->leadTimeDays, avg * p->leadTimeDays);
    printf("  Safety stock         : ceil(%.2f x %d) = %d\n", avg, SAFETY_DAYS, safety);
    printf("  Current stock        : %d (non-expired)\n", stock);
    printf("  Raw result           : %.2f + %d - %d = %.2f\n",
           avg * p->leadTimeDays, safety, stock, avg * p->leadTimeDays + safety - stock);
    printf("  RECOMMENDED ORDER    : %d unit(s) from %s (cost %.2f)\n",
           rec, p->supplier, rec * p->unitPrice);
}

/* ---------------------------------------------------------------- */
/* Reports                                                           */
/* ---------------------------------------------------------------- */
void stockValuationReport(const Warehouse *w)
{
    int i, units = 0, expiredUnits = 0;
    double total = 0.0, expiredValue = 0.0;
    printTitle("STOCK VALUATION REPORT");
    printf("%-5s %-22s %-14s %8s %10s %14s\n", "ID", "Name", "Category", "Stock", "Price", "Value");
    printLine('-', 78);
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int stock = getCurrentStock(w, p->id);
        int expired = getExpiredStock(w, p->id);
        double value = stock * p->unitPrice;
        printf("%-5d %-22.22s %-14.14s %8d %10.2f %14.2f\n",
               p->id, p->name, p->category, stock, p->unitPrice, value);
        units += stock;
        total += value;
        expiredUnits += expired;
        expiredValue += expired * p->unitPrice;
    }
    printLine('-', 78);
    printf("  Sellable stock : %d unit(s), total value %.2f\n", units, total);
    printf("  Expired stock  : %d unit(s), value %.2f (excluded above)\n", expiredUnits, expiredValue);
}

void categorySummaryReport(const Warehouse *w)
{
    const char *names[MAX_PRODUCTS];
    int products[MAX_PRODUCTS], units[MAX_PRODUCTS], sold[MAX_PRODUCTS];
    double value[MAX_PRODUCTS], revenue[MAX_PRODUCTS];
    int n = 0, i, k;

    printTitle("CATEGORY SUMMARY");
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int stock = getCurrentStock(w, p->id), s;
        for (k = 0; k < n; k++)
            if (compareIgnoreCase(names[k], p->category) == 0) break;
        if (k == n) {
            names[n] = p->category;
            products[n] = units[n] = sold[n] = 0;
            value[n] = revenue[n] = 0.0;
            n++;
        }
        products[k]++;
        units[k] += stock;
        value[k] += stock * p->unitPrice;
        for (s = 0; s < w->saleCount; s++) {
            if (w->sales[s].productId == p->id) {
                sold[k] += w->sales[s].quantity;
                revenue[k] += w->sales[s].quantity * w->sales[s].unitPrice;
            }
        }
    }
    printf("%-20s %9s %10s %14s %10s %14s\n", "Category", "Products", "Stock", "Stock value", "Units sold", "Revenue");
    printLine('-', 84);
    for (k = 0; k < n; k++)
        printf("%-20.20s %9d %10d %14.2f %10d %14.2f\n",
               names[k], products[k], units[k], value[k], sold[k], revenue[k]);
    if (n == 0) printf("  No products.\n");
}

/* per-product totals used by top-selling and ABC reports */
typedef struct {
    int    productId;
    int    units;
    double revenue;
} ProductTotal;

static int buildTotals(const Warehouse *w, ProductTotal *t)
{
    int i, s;
    for (i = 0; i < w->productCount; i++) {
        t[i].productId = w->products[i].id;
        t[i].units = 0;
        t[i].revenue = 0.0;
        for (s = 0; s < w->saleCount; s++) {
            if (w->sales[s].productId == t[i].productId) {
                t[i].units += w->sales[s].quantity;
                t[i].revenue += w->sales[s].quantity * w->sales[s].unitPrice;
            }
        }
    }
    return w->productCount;
}

/* selection sort, descending; byRevenue chooses the key */
static void selectionSortTotals(ProductTotal *t, int n, int byRevenue)
{
    int i, j;
    for (i = 0; i < n - 1; i++) {
        int best = i;
        for (j = i + 1; j < n; j++) {
            int better = byRevenue ? (t[j].revenue > t[best].revenue) : (t[j].units > t[best].units);
            if (better) best = j;
        }
        if (best != i) {
            ProductTotal tmp = t[i];
            t[i] = t[best];
            t[best] = tmp;
        }
    }
}

void topSellingReport(const Warehouse *w)
{
    static ProductTotal t[MAX_PRODUCTS];
    int n, i, top;
    printTitle("TOP-SELLING PRODUCTS (all time, by units)");
    top = readIntDefault("How many to show? [5]: ", 1, MAX_PRODUCTS, 5);
    n = buildTotals(w, t);
    selectionSortTotals(t, n, 0);
    printf("%-5s %-5s %-24s %10s %14s\n", "Rank", "ID", "Product", "Units", "Revenue");
    printLine('-', 62);
    for (i = 0; i < n && i < top; i++)
        printf("%-5d %-5d %-24.24s %10d %14.2f\n", i + 1, t[i].productId,
               getProductName(w, t[i].productId), t[i].units, t[i].revenue);
}

void salesByPeriodReport(const Warehouse *w)
{
    static const Sale *ptrs[MAX_SALES];
    static ProductTotal t[MAX_PRODUCTS];
    Date from, to;
    char a[12], b[12], title[80];
    int i, n = 0, units = 0, k, pc;
    double revenue = 0.0;

    printTitle("SALES BY PERIOD");
    for (;;) {
        from = readDateDefault("From date DD-MM-YYYY [30 days ago]: ", addDays(w->today, -29));
        to = readDateDefault("To date   DD-MM-YYYY [today]      : ", w->today);
        if (compareDates(from, to) > 0) printf("  ! 'From' must not be after 'To'. Try again.\n");
        else break;
    }
    formatDate(from, a);
    formatDate(to, b);
    sprintf(title, "SALES FROM %s TO %s", a, b);
    printTitle(title);

    for (i = 0; i < w->saleCount; i++)
        if (compareDates(w->sales[i].date, from) >= 0 && compareDates(w->sales[i].date, to) <= 0)
            ptrs[n++] = &w->sales[i];
    sortSalesByDate(ptrs, n);
    printSaleHeader();
    for (i = 0; i < n; i++) {
        printSaleRow(w, ptrs[i]);
        units += ptrs[i]->quantity;
        revenue += ptrs[i]->quantity * ptrs[i]->unitPrice;
    }
    printLine('-', 84);
    printf("  %d sale(s), %d unit(s), revenue %.2f over %d day(s) (avg %.2f/day)\n\n",
           n, units, revenue, daysBetween(from, to) + 1, revenue / (daysBetween(from, to) + 1));

    /* per-product summary for the period */
    pc = 0;
    for (i = 0; i < n; i++) {
        for (k = 0; k < pc; k++)
            if (t[k].productId == ptrs[i]->productId) break;
        if (k == pc) {
            t[pc].productId = ptrs[i]->productId;
            t[pc].units = 0;
            t[pc].revenue = 0.0;
            pc++;
        }
        t[k].units += ptrs[i]->quantity;
        t[k].revenue += ptrs[i]->quantity * ptrs[i]->unitPrice;
    }
    selectionSortTotals(t, pc, 1);
    printf("%-5s %-24s %10s %14s\n", "ID", "Product (period summary)", "Units", "Revenue");
    printLine('-', 56);
    for (k = 0; k < pc; k++)
        printf("%-5d %-24.24s %10d %14.2f\n", t[k].productId,
               getProductName(w, t[k].productId), t[k].units, t[k].revenue);
}

/* ABC: A = first 80% of revenue, B = next 15%, C = remaining 5% */
static char abcClassOf(double cumulativeBefore, double revenue)
{
    if (revenue <= 0.0) return 'C';
    if (cumulativeBefore < 80.0) return 'A';
    if (cumulativeBefore < 95.0) return 'B';
    return 'C';
}

void abcClassificationReport(const Warehouse *w)
{
    static ProductTotal t[MAX_PRODUCTS];
    int n, i, countA = 0, countB = 0, countC = 0;
    double total = 0.0, cumulative = 0.0;

    printTitle("ABC CLASSIFICATION (by sales revenue)");
    printf("  A = items making the first 80%% of revenue (tight control)\n");
    printf("  B = next 15%%, C = last 5%% / no sales (simple control)\n\n");
    n = buildTotals(w, t);
    selectionSortTotals(t, n, 1);
    for (i = 0; i < n; i++) total += t[i].revenue;
    printf("%-5s %-24s %14s %8s %8s %6s\n", "ID", "Product", "Revenue", "Share%", "Cum%", "Class");
    printLine('-', 70);
    for (i = 0; i < n; i++) {
        double share = (total > 0) ? t[i].revenue * 100.0 / total : 0.0;
        char cls = abcClassOf(cumulative, t[i].revenue);
        cumulative += share;
        printf("%-5d %-24.24s %14.2f %8.2f %8.2f %6c\n", t[i].productId,
               getProductName(w, t[i].productId), t[i].revenue, share, cumulative, cls);
        if (cls == 'A') countA++;
        else if (cls == 'B') countB++;
        else countC++;
    }
    printf("\n  Class A: %d | Class B: %d | Class C: %d | Total revenue: %.2f\n",
           countA, countB, countC, total);
}

void deadStockReport(const Warehouse *w)
{
    int i, s, days, n = 0;
    double value = 0.0;
    char title[80];

    days = readIntDefault("No sale for how many days counts as dead stock? [30]: ", 1, 3650, DEAD_STOCK_DAYS);
    sprintf(title, "DEAD-STOCK DETECTION (in stock, no sale in last %d days)", days);
    printTitle(title);
    printf("%-5s %-22s %8s %14s %-16s\n", "ID", "Name", "Stock", "Value", "Last sale");
    printLine('-', 70);
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int stock = getCurrentStock(w, p->id), hasSale = 0;
        Date last = {0, 0, 0};
        char buf[12] = "never";
        if (stock <= 0) continue;
        for (s = 0; s < w->saleCount; s++) {
            if (w->sales[s].productId == p->id &&
                (!hasSale || compareDates(w->sales[s].date, last) > 0)) {
                last = w->sales[s].date;
                hasSale = 1;
            }
        }
        if (!hasSale || daysBetween(last, w->today) >= days) {
            if (hasSale) formatDate(last, buf);
            printf("%-5d %-22.22s %8d %14.2f %-16s\n", p->id, p->name, stock, stock * p->unitPrice, buf);
            n++;
            value += stock * p->unitPrice;
        }
    }
    if (n == 0) printf("  No dead stock found.\n");
    else printf("  %d dead-stock product(s), capital tied up: %.2f\n", n, value);
}

void supplierReport(const Warehouse *w)
{
    const char *names[MAX_PRODUCTS];
    int products[MAX_PRODUCTS], low[MAX_PRODUCTS], orderUnits[MAX_PRODUCTS];
    double orderCost[MAX_PRODUCTS];
    int n = 0, i, k;

    printTitle("SUPPLIER MANAGEMENT SUMMARY");
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int rec = recommendedOrderQty(w, p, NULL, NULL);
        for (k = 0; k < n; k++)
            if (compareIgnoreCase(names[k], p->supplier) == 0) break;
        if (k == n) {
            names[n] = p->supplier;
            products[n] = low[n] = orderUnits[n] = 0;
            orderCost[n] = 0.0;
            n++;
        }
        products[k]++;
        if (getCurrentStock(w, p->id) < p->reorderLevel) low[k]++;
        orderUnits[k] += rec;
        orderCost[k] += rec * p->unitPrice;
    }
    printf("%-22s %9s %10s %13s %14s\n", "Supplier", "Products", "Low stock", "Units to buy", "Order cost");
    printLine('-', 72);
    for (k = 0; k < n; k++)
        printf("%-22.22s %9d %10d %13d %14.2f\n", names[k], products[k], low[k], orderUnits[k], orderCost[k]);
    if (n == 0) printf("  No suppliers.\n");
}

/* ---------------------------------------------------------------- */
/* CSV export                                                        */
/* ---------------------------------------------------------------- */
static void csvText(FILE *f, const char *s)
{
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"') fputc('"', f);
        fputc(*s, f);
    }
    fputc('"', f);
}

void exportCSV(const Warehouse *w)
{
    FILE *f;
    int i;
    char d1[12], d2[12];

    printTitle("CSV EXPORT");
    makeDirectory(EXPORT_DIR);

    f = fopen(EXPORT_DIR "/products.csv", "w");
    if (f == NULL) { printf("  ! Cannot write export files.\n"); return; }
    fprintf(f, "id,name,category,unit_price,supplier,reorder_level,lead_time_days,stock,stock_value\n");
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int stock = getCurrentStock(w, p->id);
        fprintf(f, "%d,", p->id); csvText(f, p->name); fputc(',', f); csvText(f, p->category);
        fprintf(f, ",%.2f,", p->unitPrice); csvText(f, p->supplier);
        fprintf(f, ",%d,%d,%d,%.2f\n", p->reorderLevel, p->leadTimeDays, stock, stock * p->unitPrice);
    }
    fclose(f);

    f = fopen(EXPORT_DIR "/batches.csv", "w");
    if (f == NULL) return;
    fprintf(f, "batch_id,product_id,product,quantity,received,expiry,status\n");
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        formatDate(b->received, d1);
        formatDate(b->expiry, d2);
        fprintf(f, "%d,%d,", b->batchId, b->productId); csvText(f, getProductName(w, b->productId));
        fprintf(f, ",%d,%s,%s,%s\n", b->quantity, d1, d2, isBatchExpired(w, b) ? "EXPIRED" : "OK");
    }
    fclose(f);

    f = fopen(EXPORT_DIR "/sales.csv", "w");
    if (f == NULL) return;
    fprintf(f, "sale_id,date,product_id,product,quantity,unit_price,amount\n");
    for (i = 0; i < w->saleCount; i++) {
        const Sale *s = &w->sales[i];
        formatDate(s->date, d1);
        fprintf(f, "%d,%s,%d,", s->saleId, d1, s->productId); csvText(f, getProductName(w, s->productId));
        fprintf(f, ",%d,%.2f,%.2f\n", s->quantity, s->unitPrice, s->quantity * s->unitPrice);
    }
    fclose(f);

    f = fopen(EXPORT_DIR "/restock.csv", "w");
    if (f == NULL) return;
    fprintf(f, "product_id,product,supplier,stock,avg_daily_sales,lead_time,safety_stock,recommended_qty\n");
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        double avg;
        int safety, rec = recommendedOrderQty(w, p, &avg, &safety);
        fprintf(f, "%d,", p->id); csvText(f, p->name); fputc(',', f); csvText(f, p->supplier);
        fprintf(f, ",%d,%.2f,%d,%d,%d\n", getCurrentStock(w, p->id), avg, p->leadTimeDays, safety, rec);
    }
    fclose(f);

    printf("  Exported: %s/products.csv, batches.csv, sales.csv, restock.csv\n", EXPORT_DIR);
}
