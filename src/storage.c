/*
 * storage.c - File persistence (text files, '|' delimited) and sample data.
 *
 *   data/products.txt : id|name|category|price|supplier|reorder|lead
 *   data/batches.txt  : batchId|productId|qty|DD-MM-YYYY expiry|DD-MM-YYYY received
 *   data/sales.txt    : saleId|productId|qty|unitPrice|DD-MM-YYYY date
 */
#include "warehouse.h"
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

void makeDirectory(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

static int maxInt(int a, int b) { return a > b ? a : b; }

int loadAll(Warehouse *w)
{
    FILE *f;
    char line[512];
    int found = 0;

    w->productCount = w->batchCount = w->saleCount = 0;
    w->nextProductId = w->nextBatchId = w->nextSaleId = 1;

    f = fopen(PRODUCTS_FILE, "r");
    if (f != NULL) {
        found = 1;
        while (fgets(line, sizeof line, f) && w->productCount < MAX_PRODUCTS) {
            Product p;
            if (sscanf(line, "%d|%49[^|]|%29[^|]|%lf|%49[^|]|%d|%d",
                       &p.id, p.name, p.category, &p.unitPrice, p.supplier,
                       &p.reorderLevel, &p.leadTimeDays) == 7) {
                w->products[w->productCount++] = p;
                w->nextProductId = maxInt(w->nextProductId, p.id + 1);
            }
        }
        fclose(f);
    }

    f = fopen(BATCHES_FILE, "r");
    if (f != NULL) {
        while (fgets(line, sizeof line, f) && w->batchCount < MAX_BATCHES) {
            Batch b;
            if (sscanf(line, "%d|%d|%d|%d-%d-%d|%d-%d-%d",
                       &b.batchId, &b.productId, &b.quantity,
                       &b.expiry.day, &b.expiry.month, &b.expiry.year,
                       &b.received.day, &b.received.month, &b.received.year) == 9 &&
                isValidDate(b.expiry) && isValidDate(b.received)) {
                w->batches[w->batchCount++] = b;
                w->nextBatchId = maxInt(w->nextBatchId, b.batchId + 1);
            }
        }
        fclose(f);
    }

    f = fopen(SALES_FILE, "r");
    if (f != NULL) {
        while (fgets(line, sizeof line, f) && w->saleCount < MAX_SALES) {
            Sale s;
            if (sscanf(line, "%d|%d|%d|%lf|%d-%d-%d",
                       &s.saleId, &s.productId, &s.quantity, &s.unitPrice,
                       &s.date.day, &s.date.month, &s.date.year) == 7 &&
                isValidDate(s.date)) {
                w->sales[w->saleCount++] = s;
                w->nextSaleId = maxInt(w->nextSaleId, s.saleId + 1);
            }
        }
        fclose(f);
    }
    return found;
}

int saveAll(const Warehouse *w)
{
    FILE *f;
    int i;
    char d1[12], d2[12];

    makeDirectory(DATA_DIR);

    f = fopen(PRODUCTS_FILE, "w");
    if (f == NULL) { printf("  ! Could not save %s\n", PRODUCTS_FILE); return 0; }
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        fprintf(f, "%d|%s|%s|%.2f|%s|%d|%d\n", p->id, p->name, p->category,
                p->unitPrice, p->supplier, p->reorderLevel, p->leadTimeDays);
    }
    fclose(f);

    f = fopen(BATCHES_FILE, "w");
    if (f == NULL) { printf("  ! Could not save %s\n", BATCHES_FILE); return 0; }
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        formatDate(b->expiry, d1);
        formatDate(b->received, d2);
        fprintf(f, "%d|%d|%d|%s|%s\n", b->batchId, b->productId, b->quantity, d1, d2);
    }
    fclose(f);

    f = fopen(SALES_FILE, "w");
    if (f == NULL) { printf("  ! Could not save %s\n", SALES_FILE); return 0; }
    for (i = 0; i < w->saleCount; i++) {
        const Sale *s = &w->sales[i];
        formatDate(s->date, d1);
        fprintf(f, "%d|%d|%d|%.2f|%s\n", s->saleId, s->productId, s->quantity, s->unitPrice, d1);
    }
    fclose(f);
    return 1;
}

/* ---------------------------------------------------------------- */
/* Sample data, built relative to "today" so every alert shows up    */
/* ---------------------------------------------------------------- */
static void addProduct(Warehouse *w, const char *name, const char *cat, double price,
                       const char *sup, int reorder, int lead)
{
    Product *p = &w->products[w->productCount++];
    p->id = w->nextProductId++;
    strcpy(p->name, name);
    strcpy(p->category, cat);
    p->unitPrice = price;
    strcpy(p->supplier, sup);
    p->reorderLevel = reorder;
    p->leadTimeDays = lead;
}

static void addBatch(Warehouse *w, int pid, int qty, int expiresInDays, int receivedDaysAgo)
{
    Batch *b = &w->batches[w->batchCount++];
    b->batchId = w->nextBatchId++;
    b->productId = pid;
    b->quantity = qty;
    b->expiry = addDays(w->today, expiresInDays);
    b->received = addDays(w->today, -receivedDaysAgo);
}

static void addSale(Warehouse *w, int pid, int qty, int daysAgo)
{
    Sale *s = &w->sales[w->saleCount++];
    int pi = findProductIndexById(w, pid);
    s->saleId = w->nextSaleId++;
    s->productId = pid;
    s->quantity = qty;
    s->unitPrice = w->products[pi].unitPrice;
    s->date = addDays(w->today, -daysAgo);
}

void generateSampleData(Warehouse *w)
{
    /* daily demand pattern per product (units/day), product 8 never sells */
    static const int baseDemand[] = {0, 6, 4, 3, 5, 2, 1, 2, 0};
    unsigned int seed = 12345u;
    int day, pid;

    w->productCount = w->batchCount = w->saleCount = 0;
    w->nextProductId = w->nextBatchId = w->nextSaleId = 1;

    addProduct(w, "Fresh Milk 1L",      "Dairy",         95.00, "Green Valley Dairy",     40, 2);
    addProduct(w, "Mineral Water 500ml","Beverages",     20.00, "Aqua Fresh Ltd",   50, 5);
    addProduct(w, "Potato Chips 100g",  "Snacks",        40.00, "Crunchy Foods",    30, 7);
    addProduct(w, "Whole Wheat Bread",  "Bakery",        60.00, "Golden Bakers",    25, 2);
    addProduct(w, "Cheddar Cheese 200g","Dairy",        320.00, "Green Valley Dairy",     10, 5);
    addProduct(w, "Hand Wash 250ml",    "Personal Care",150.00, "CleanCo",          15, 10);
    addProduct(w, "Instant Noodles",    "Snacks",        25.00, "Crunchy Foods",    20, 7);
    addProduct(w, "Scented Candle",     "Household",    450.00, "HomeGlow",          5, 14);

    /* batches: (product, qty, expires in N days, received N days ago) */
    addBatch(w, 1, 12,  -2, 9);   /* EXPIRED milk                     */
    addBatch(w, 1, 18,   3, 4);   /* near-expiry milk -> low stock    */
    addBatch(w, 2, 240, 300, 20);
    addBatch(w, 3, 25,  120, 25); /* low stock chips                  */
    addBatch(w, 3, 10,  150, 3);
    addBatch(w, 4, 14,   2, 1);   /* near-expiry bread -> low stock   */
    addBatch(w, 5, 30,  45, 15);
    addBatch(w, 6, 60,  700, 40);
    addBatch(w, 7, 120, 200, 12);
    addBatch(w, 8, 22,  900, 75); /* dead stock: never sold           */

    /* 30 days of deterministic pseudo-random sales */
    for (day = 29; day >= 0; day--) {
        for (pid = 1; pid <= 7; pid++) {
            int qty;
            seed = seed * 1103515245u + 12345u;
            qty = baseDemand[pid] + (int)((seed >> 16) % 3) - 1;
            if (qty > 0) addSale(w, pid, qty, day);
        }
    }
}
