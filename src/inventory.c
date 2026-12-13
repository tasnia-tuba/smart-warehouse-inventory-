/*
 * inventory.c - MEMBER 2: inventory transactions, expiry monitoring and
 * stock validation.
 *
 * - Stock-in creates a batch (quantity, expiry date, received date).
 * - Stock-out consumes batches First-Expired-First-Out (FEFO) and rejects
 *   any quantity larger than the available (non-expired) stock.
 * - A batch is EXPIRED when its expiry date is before today.
 */
#include "warehouse.h"
#include <limits.h>

/* ---------------------------------------------------------------- */
/* Stock queries                                                     */
/* ---------------------------------------------------------------- */
int isBatchExpired(const Warehouse *w, const Batch *b)
{
    return compareDates(b->expiry, w->today) < 0;
}

/* Sellable stock = sum of non-expired batches. */
int getCurrentStock(const Warehouse *w, int productId)
{
    int i, total = 0;
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        if (b->productId == productId && !isBatchExpired(w, b)) total += b->quantity;
    }
    return total;
}

int getExpiredStock(const Warehouse *w, int productId)
{
    int i, total = 0;
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        if (b->productId == productId && isBatchExpired(w, b)) total += b->quantity;
    }
    return total;
}

/* Earliest expiry among sellable batches. Returns 0 if there is none. */
int getEarliestExpiry(const Warehouse *w, int productId, Date *out)
{
    int i, found = 0;
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        if (b->productId != productId || b->quantity <= 0 || isBatchExpired(w, b)) continue;
        if (!found || compareDates(b->expiry, *out) < 0) {
            *out = b->expiry;
            found = 1;
        }
    }
    return found;
}

void removeEmptyBatches(Warehouse *w)
{
    int i, j = 0;
    for (i = 0; i < w->batchCount; i++)
        if (w->batches[i].quantity > 0) w->batches[j++] = w->batches[i];
    w->batchCount = j;
}

/* Insertion sort of batch indexes by expiry date (then received date). */
static void sortBatchIndexesByExpiry(const Warehouse *w, int *idx, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        int key = idx[i];
        j = i - 1;
        while (j >= 0) {
            const Batch *a = &w->batches[idx[j]];
            const Batch *k = &w->batches[key];
            int c = compareDates(a->expiry, k->expiry);
            if (c == 0) c = compareDates(a->received, k->received);
            if (c <= 0) break;
            idx[j + 1] = idx[j];
            j--;
        }
        idx[j + 1] = key;
    }
}

/* ---------------------------------------------------------------- */
/* Stock in                                                          */
/* ---------------------------------------------------------------- */
void stockIn(Warehouse *w)
{
    Batch b;
    Product *p;
    char buf[12], todayBuf[12];
    int id;

    printTitle("STOCK IN - RECEIVE NEW BATCH");
    if (w->batchCount >= MAX_BATCHES) {
        printf("  ! Batch storage is full (%d).\n", MAX_BATCHES);
        return;
    }
    id = readInt("Product ID: ", 1, INT_MAX);
    p = findProductById(w, id);
    if (p == NULL) {
        printf("  ! No product with ID %d. Register it first.\n", id);
        return;
    }
    printf("  Product: %s (current stock %d)\n", p->name, getCurrentStock(w, id));

    b.productId = id;
    b.quantity = readInt("Quantity received: ", 1, 1000000);

    formatDate(w->today, todayBuf);
    for (;;) {
        char prompt[80];
        sprintf(prompt, "Received date DD-MM-YYYY [%s]: ", todayBuf);
        b.received = readDateDefault(prompt, w->today);
        if (compareDates(b.received, w->today) > 0)
            printf("  ! Received date cannot be in the future (today is %s).\n", todayBuf);
        else
            break;
    }
    for (;;) {
        b.expiry = readDate("Expiry date DD-MM-YYYY: ");
        if (compareDates(b.expiry, b.received) <= 0)
            printf("  ! Expiry date must be after the received date.\n");
        else if (compareDates(b.expiry, w->today) < 0)
            printf("  ! This batch is already expired (today is %s). Enter a valid expiry.\n", todayBuf);
        else
            break;
    }

    b.batchId = w->nextBatchId++;
    w->batches[w->batchCount++] = b;
    saveAll(w);
    formatDate(b.expiry, buf);
    printf("\n  Batch #%d created: %d x %s, expires %s. New stock: %d\n",
           b.batchId, b.quantity, p->name, buf, getCurrentStock(w, id));
}

/* ---------------------------------------------------------------- */
/* Stock out (FEFO)                                                  */
/* ---------------------------------------------------------------- */
int consumeStockFEFO(Warehouse *w, int productId, int quantity)
{
    int idx[MAX_BATCHES];
    int n = 0, i, remaining = quantity;
    int available = getCurrentStock(w, productId);
    char buf[12];

    if (quantity <= 0 || quantity > available) return 0; /* rejected */

    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        if (b->productId == productId && b->quantity > 0 && !isBatchExpired(w, b))
            idx[n++] = i;
    }
    sortBatchIndexesByExpiry(w, idx, n);

    printf("  FEFO allocation (earliest expiry first):\n");
    for (i = 0; i < n && remaining > 0; i++) {
        Batch *b = &w->batches[idx[i]];
        int take = (b->quantity < remaining) ? b->quantity : remaining;
        b->quantity -= take;
        remaining -= take;
        formatDate(b->expiry, buf);
        printf("    - Batch #%-4d exp %s : took %d, left %d\n", b->batchId, buf, take, b->quantity);
    }
    removeEmptyBatches(w);
    return 1;
}

void stockOutMenu(Warehouse *w)
{
    Product *p;
    int id, qty, available;

    printTitle("STOCK OUT (damage / transfer / internal use)");
    printf("  Use 'Sales > Record sale' for customer sales.\n");
    id = readInt("Product ID: ", 1, INT_MAX);
    p = findProductById(w, id);
    if (p == NULL) {
        printf("  ! No product with ID %d.\n", id);
        return;
    }
    available = getCurrentStock(w, id);
    printf("  Product: %s, available (non-expired) stock: %d\n", p->name, available);
    qty = readInt("Quantity to remove: ", 1, 1000000);
    if (!consumeStockFEFO(w, id, qty)) {
        printf("\n  REJECTED: requested %d but only %d unit(s) available.\n", qty, available);
        return;
    }
    saveAll(w);
    printf("  Stock-out complete. Remaining stock: %d\n", getCurrentStock(w, id));
}

/* ---------------------------------------------------------------- */
/* Batch listing                                                     */
/* ---------------------------------------------------------------- */
static void printBatchHeader(void)
{
    printf("%-7s %-5s %-22s %8s %-11s %-11s %9s %-12s\n",
           "Batch", "PID", "Product", "Qty", "Received", "Expiry", "Days left", "Status");
    printLine('-', 96);
}

static void printBatchRow(const Warehouse *w, const Batch *b)
{
    char rec[12], exp[12];
    int left = daysBetween(w->today, b->expiry);
    const char *status = "OK";
    if (left < 0) status = "EXPIRED";
    else if (left <= NEAR_EXPIRY_DAYS) status = "NEAR EXPIRY";
    formatDate(b->received, rec);
    formatDate(b->expiry, exp);
    printf("#%-6d %-5d %-22.22s %8d %-11s %-11s %9d %-12s\n",
           b->batchId, b->productId, getProductName(w, b->productId),
           b->quantity, rec, exp, left, status);
}

void listBatches(const Warehouse *w)
{
    int idx[MAX_BATCHES];
    int i, filter;

    printTitle("BATCHES (sorted by expiry date)");
    filter = readIntDefault("Product ID to filter (Enter = all): ", 1, INT_MAX, 0);
    for (i = 0; i < w->batchCount; i++) idx[i] = i;
    sortBatchIndexesByExpiry(w, idx, w->batchCount);
    printBatchHeader();
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[idx[i]];
        if (filter == 0 || b->productId == filter) printBatchRow(w, b);
    }
}

/* ---------------------------------------------------------------- */
/* Alerts                                                            */
/* ---------------------------------------------------------------- */
int countLowStock(const Warehouse *w)
{
    int i, n = 0;
    for (i = 0; i < w->productCount; i++)
        if (getCurrentStock(w, w->products[i].id) < w->products[i].reorderLevel) n++;
    return n;
}

int countNearExpiry(const Warehouse *w, int days)
{
    int i, n = 0;
    for (i = 0; i < w->batchCount; i++) {
        int left = daysBetween(w->today, w->batches[i].expiry);
        if (left >= 0 && left <= days) n++;
    }
    return n;
}

int countExpiredBatches(const Warehouse *w)
{
    int i, n = 0;
    for (i = 0; i < w->batchCount; i++)
        if (isBatchExpired(w, &w->batches[i])) n++;
    return n;
}

void lowStockAlert(const Warehouse *w)
{
    int i, n = 0;
    printTitle("LOW-STOCK ALERT (stock below reorder level)");
    printf("%-5s %-22s %-14s %8s %8s %9s\n", "ID", "Name", "Category", "Stock", "Reorder", "Shortfall");
    printLine('-', 72);
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int stock = getCurrentStock(w, p->id);
        if (stock < p->reorderLevel) {
            printf("%-5d %-22.22s %-14.14s %8d %8d %9d\n",
                   p->id, p->name, p->category, stock, p->reorderLevel, p->reorderLevel - stock);
            n++;
        }
    }
    if (n == 0) printf("  All products are at or above their reorder level.\n");
    else printf("  %d product(s) need attention. See Restocking for order quantities.\n", n);
}

void nearExpiryAlert(const Warehouse *w)
{
    int idx[MAX_BATCHES];
    int i, n = 0, days;
    char title[80];

    days = readIntDefault("Near-expiry window in days [7]: ", 0, 3650, NEAR_EXPIRY_DAYS);
    sprintf(title, "NEAR-EXPIRY ALERT (expiring within %d day(s))", days);
    printTitle(title);
    for (i = 0; i < w->batchCount; i++) {
        int left = daysBetween(w->today, w->batches[i].expiry);
        if (left >= 0 && left <= days) idx[n++] = i;
    }
    sortBatchIndexesByExpiry(w, idx, n);
    printBatchHeader();
    for (i = 0; i < n; i++) printBatchRow(w, &w->batches[idx[i]]);
    if (n == 0) printf("  No batches expire within %d day(s).\n", days);
    else printf("  %d batch(es) should be sold or discounted soon.\n", n);
}

void expiredAlert(const Warehouse *w)
{
    int i, n = 0, units = 0;
    double value = 0.0;
    printTitle("EXPIRED BATCHES (flagged - cannot be sold)");
    printBatchHeader();
    for (i = 0; i < w->batchCount; i++) {
        const Batch *b = &w->batches[i];
        if (isBatchExpired(w, b)) {
            int pi = findProductIndexById(w, b->productId);
            printBatchRow(w, b);
            n++;
            units += b->quantity;
            if (pi >= 0) value += b->quantity * w->products[pi].unitPrice;
        }
    }
    if (n == 0) printf("  No expired batches.\n");
    else printf("  %d expired batch(es), %d unit(s), value lost: %.2f\n", n, units, value);
}

void disposeExpiredBatches(Warehouse *w)
{
    int i, j = 0, removed = 0, units = 0;
    int count = countExpiredBatches(w);
    printTitle("DISPOSE EXPIRED BATCHES");
    if (count == 0) {
        printf("  Nothing to dispose.\n");
        return;
    }
    if (!readYesNo("Remove all expired batches from inventory? (y/n): ")) {
        printf("  Cancelled.\n");
        return;
    }
    for (i = 0; i < w->batchCount; i++) {
        if (isBatchExpired(w, &w->batches[i])) {
            removed++;
            units += w->batches[i].quantity;
        } else {
            w->batches[j++] = w->batches[i];
        }
    }
    w->batchCount = j;
    saveAll(w);
    printf("  Disposed %d batch(es), %d unit(s).\n", removed, units);
}
