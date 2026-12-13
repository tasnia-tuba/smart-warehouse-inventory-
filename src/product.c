/*
 * product.c - MEMBER 1: product registration, categorization and search.
 *
 * Products are stored in an array of structures kept in ascending ID order
 * (new products always get the next, larger ID), so search by ID uses
 * binary search. Sorting uses a student-implemented insertion sort over an
 * array of pointers, with the comparison chosen through a function pointer.
 */
#include "warehouse.h"
#include <string.h>
#include <limits.h>

/* ---------------------------------------------------------------- */
/* Searching                                                         */
/* ---------------------------------------------------------------- */
int findProductIndexById(const Warehouse *w, int id)
{
    int low = 0, high = w->productCount - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        if (w->products[mid].id == id) return mid;
        if (w->products[mid].id < id) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

Product *findProductById(Warehouse *w, int id)
{
    int i = findProductIndexById(w, id);
    return (i < 0) ? NULL : &w->products[i];
}

const char *getProductName(const Warehouse *w, int id)
{
    int i = findProductIndexById(w, id);
    return (i < 0) ? "(deleted product)" : w->products[i].name;
}

static int findProductIndexByName(const Warehouse *w, const char *name)
{
    int i;
    for (i = 0; i < w->productCount; i++)
        if (compareIgnoreCase(w->products[i].name, name) == 0) return i;
    return -1;
}

/* ---------------------------------------------------------------- */
/* Table output                                                      */
/* ---------------------------------------------------------------- */
void printProductHeader(void)
{
    printf("%-5s %-22s %-14s %10s %-16s %7s %5s %7s %-11s\n",
           "ID", "Name", "Category", "Price", "Supplier", "Reorder", "Lead", "Stock", "Next Expiry");
    printLine('-', 96);
}

void printProductRow(const Warehouse *w, const Product *p)
{
    char expBuf[12] = "-";
    Date exp;
    if (getEarliestExpiry(w, p->id, &exp)) formatDate(exp, expBuf);
    printf("%-5d %-22.22s %-14.14s %10.2f %-16.16s %7d %5d %7d %-11s\n",
           p->id, p->name, p->category, p->unitPrice, p->supplier,
           p->reorderLevel, p->leadTimeDays, getCurrentStock(w, p->id), expBuf);
}

void listProducts(const Warehouse *w)
{
    int i;
    printTitle("ALL PRODUCTS");
    if (w->productCount == 0) {
        printf("  No products registered yet.\n");
        return;
    }
    printProductHeader();
    for (i = 0; i < w->productCount; i++) printProductRow(w, &w->products[i]);
    printf("  %d product(s).\n", w->productCount);
}

/* ---------------------------------------------------------------- */
/* Register / update / delete                                        */
/* ---------------------------------------------------------------- */
void registerProduct(Warehouse *w)
{
    Product p;
    printTitle("REGISTER NEW PRODUCT");
    if (w->productCount >= MAX_PRODUCTS) {
        printf("  ! Product list is full (%d).\n", MAX_PRODUCTS);
        return;
    }
    readText("Name                 : ", p.name, NAME_LEN);
    if (findProductIndexByName(w, p.name) >= 0) {
        printf("  ! A product named '%s' already exists. Registration cancelled.\n", p.name);
        return;
    }
    readText("Category             : ", p.category, CAT_LEN);
    p.unitPrice = readDouble("Unit price           : ", 0.01, 10000000.0);
    readText("Supplier             : ", p.supplier, SUP_LEN);
    p.reorderLevel = readInt("Reorder level (units): ", 0, 1000000);
    p.leadTimeDays = readIntDefault("Lead time days [7]   : ", 1, 365, DEFAULT_LEAD_TIME);

    p.id = w->nextProductId++;
    w->products[w->productCount++] = p; /* IDs increase, so array stays sorted */
    saveAll(w);
    printf("\n  Product '%s' registered with ID %d.\n", p.name, p.id);
}

void updateProduct(Warehouse *w)
{
    char buf[NAME_LEN];
    char prompt[128];
    Product *p;
    int id;

    printTitle("UPDATE PRODUCT");
    id = readInt("Product ID to update: ", 1, INT_MAX);
    p = findProductById(w, id);
    if (p == NULL) {
        printf("  ! No product with ID %d.\n", id);
        return;
    }
    printProductHeader();
    printProductRow(w, p);
    printf("\n  Press Enter to keep the current value.\n");

    sprintf(prompt, "Name [%s]: ", p->name);
    readLine(prompt, buf, NAME_LEN);
    if (buf[0] != '\0' && strchr(buf, '|') == NULL) {
        int other = findProductIndexByName(w, buf);
        if (other >= 0 && w->products[other].id != p->id)
            printf("  ! Another product already uses that name - name kept.\n");
        else
            strcpy(p->name, buf);
    }
    sprintf(prompt, "Category [%s]: ", p->category);
    readLine(prompt, buf, CAT_LEN);
    if (buf[0] != '\0' && strchr(buf, '|') == NULL) strcpy(p->category, buf);

    sprintf(prompt, "Unit price [%.2f]: ", p->unitPrice);
    p->unitPrice = readDoubleDefault(prompt, 0.01, 10000000.0, p->unitPrice);

    sprintf(prompt, "Supplier [%s]: ", p->supplier);
    readLine(prompt, buf, SUP_LEN);
    if (buf[0] != '\0' && strchr(buf, '|') == NULL) strcpy(p->supplier, buf);

    sprintf(prompt, "Reorder level [%d]: ", p->reorderLevel);
    p->reorderLevel = readIntDefault(prompt, 0, 1000000, p->reorderLevel);

    sprintf(prompt, "Lead time days [%d]: ", p->leadTimeDays);
    p->leadTimeDays = readIntDefault(prompt, 1, 365, p->leadTimeDays);

    saveAll(w);
    printf("\n  Product %d updated.\n", p->id);
}

void deleteProduct(Warehouse *w)
{
    int id, index, i, j, removedBatches = 0;
    printTitle("DELETE PRODUCT");
    id = readInt("Product ID to delete: ", 1, INT_MAX);
    index = findProductIndexById(w, id);
    if (index < 0) {
        printf("  ! No product with ID %d.\n", id);
        return;
    }
    printProductHeader();
    printProductRow(w, &w->products[index]);
    if (!readYesNo("Delete this product and all of its batches? (y/n): ")) {
        printf("  Delete cancelled.\n");
        return;
    }
    /* remove the product's batches (sales history is kept) */
    for (i = 0, j = 0; i < w->batchCount; i++) {
        if (w->batches[i].productId == id) removedBatches++;
        else w->batches[j++] = w->batches[i];
    }
    w->batchCount = j;
    /* shift remaining products left to keep the array sorted by ID */
    for (i = index; i < w->productCount - 1; i++)
        w->products[i] = w->products[i + 1];
    w->productCount--;
    saveAll(w);
    printf("  Product %d deleted (%d batch(es) removed; sales history kept).\n", id, removedBatches);
}

/* ---------------------------------------------------------------- */
/* Categorization                                                    */
/* ---------------------------------------------------------------- */
void listCategories(const Warehouse *w)
{
    const char *names[MAX_PRODUCTS];
    int counts[MAX_PRODUCTS];
    int n = 0, i, k;

    printTitle("PRODUCT CATEGORIES");
    for (i = 0; i < w->productCount; i++) {
        for (k = 0; k < n; k++)
            if (compareIgnoreCase(names[k], w->products[i].category) == 0) break;
        if (k == n) {
            names[n] = w->products[i].category;
            counts[n++] = 0;
        }
        counts[k]++;
    }
    if (n == 0) {
        printf("  No categories yet.\n");
        return;
    }
    printf("%-25s %s\n", "Category", "Products");
    printLine('-', 40);
    for (k = 0; k < n; k++) printf("%-25s %d\n", names[k], counts[k]);
}

/* ---------------------------------------------------------------- */
/* Search menu                                                       */
/* ---------------------------------------------------------------- */
void searchProductsMenu(Warehouse *w)
{
    char term[NAME_LEN];
    int choice, i, found = 0;

    printTitle("SEARCH / FILTER PRODUCTS");
    printf("  1. By ID (binary search)\n");
    printf("  2. By name (partial match)\n");
    printf("  3. By category\n");
    printf("  4. By supplier\n");
    printf("  0. Back\n");
    choice = readInt("Choice: ", 0, 4);
    if (choice == 0) return;

    if (choice == 1) {
        int id = readInt("Product ID: ", 1, INT_MAX);
        Product *p = findProductById(w, id);
        if (p == NULL) {
            printf("  No product with ID %d.\n", id);
        } else {
            printProductHeader();
            printProductRow(w, p);
        }
        return;
    }

    readText("Search text: ", term, NAME_LEN);
    printf("\n");
    printProductHeader();
    for (i = 0; i < w->productCount; i++) {
        const Product *p = &w->products[i];
        int match = 0;
        if (choice == 2) match = containsIgnoreCase(p->name, term);
        if (choice == 3) match = containsIgnoreCase(p->category, term);
        if (choice == 4) match = containsIgnoreCase(p->supplier, term);
        if (match) {
            printProductRow(w, p);
            found++;
        }
    }
    printf("  %d match(es) for '%s'.\n", found, term);
}

/* ---------------------------------------------------------------- */
/* Sorting (insertion sort on an array of pointers)                  */
/* ---------------------------------------------------------------- */
typedef int (*ProductCompare)(const Warehouse *, const Product *, const Product *);

static int byStock(const Warehouse *w, const Product *a, const Product *b)
{
    int x = getCurrentStock(w, a->id), y = getCurrentStock(w, b->id);
    return (x > y) - (x < y);
}

static int byPrice(const Warehouse *w, const Product *a, const Product *b)
{
    (void)w;
    return (a->unitPrice > b->unitPrice) - (a->unitPrice < b->unitPrice);
}

static int byExpiry(const Warehouse *w, const Product *a, const Product *b)
{
    Date da, db;
    int hasA = getEarliestExpiry(w, a->id, &da);
    int hasB = getEarliestExpiry(w, b->id, &db);
    if (!hasA && !hasB) return 0;
    if (!hasA) return 1;   /* products without stock go last */
    if (!hasB) return -1;
    return compareDates(da, db);
}

static int byName(const Warehouse *w, const Product *a, const Product *b)
{
    (void)w;
    return compareIgnoreCase(a->name, b->name);
}

static void insertionSortProducts(const Warehouse *w, const Product **arr, int n,
                                  ProductCompare cmp, int descending)
{
    int i, j;
    for (i = 1; i < n; i++) {
        const Product *key = arr[i];
        j = i - 1;
        while (j >= 0) {
            int c = cmp(w, arr[j], key);
            if (descending) c = -c;
            if (c <= 0) break;
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

void sortProductsMenu(const Warehouse *w)
{
    const Product *ptrs[MAX_PRODUCTS];
    ProductCompare cmp = NULL;
    int choice, descending, i;

    printTitle("SORT PRODUCTS (insertion sort)");
    printf("  1. By stock quantity\n");
    printf("  2. By unit price\n");
    printf("  3. By nearest expiry date\n");
    printf("  4. By name\n");
    printf("  0. Back\n");
    choice = readInt("Choice: ", 0, 4);
    if (choice == 0) return;
    descending = readInt("Order: 1 = ascending, 2 = descending: ", 1, 2) == 2;

    switch (choice) {
        case 1: cmp = byStock; break;
        case 2: cmp = byPrice; break;
        case 3: cmp = byExpiry; break;
        default: cmp = byName; break;
    }
    for (i = 0; i < w->productCount; i++) ptrs[i] = &w->products[i];
    insertionSortProducts(w, ptrs, w->productCount, cmp, descending);

    printf("\n");
    printProductHeader();
    for (i = 0; i < w->productCount; i++) printProductRow(w, ptrs[i]);
}
