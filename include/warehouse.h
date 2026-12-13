/*
 * Smart Warehouse and Inventory Optimization System
 * CSE 0613 111L - Structured Programming Lab - Project 8
 *
 * warehouse.h : shared data structures, constants and function prototypes.
 */
#ifndef WAREHOUSE_H
#define WAREHOUSE_H

#include <stdio.h>

/* ------------------------------------------------------------------ */
/* Capacity limits (arrays of structures)                              */
/* ------------------------------------------------------------------ */
#define MAX_PRODUCTS 500
#define MAX_BATCHES  2000
#define MAX_SALES    5000

#define NAME_LEN 50
#define CAT_LEN  30
#define SUP_LEN  50

/* ------------------------------------------------------------------ */
/* Files                                                               */
/* ------------------------------------------------------------------ */
#define DATA_DIR      "data"
#define PRODUCTS_FILE "data/products.txt"
#define BATCHES_FILE  "data/batches.txt"
#define SALES_FILE    "data/sales.txt"
#define EXPORT_DIR    "export"

/* ------------------------------------------------------------------ */
/* Stock policy parameters (documented restocking formula)             */
/* ------------------------------------------------------------------ */
#define DEFAULT_LEAD_TIME   7   /* days a supplier needs to deliver     */
#define SAFETY_DAYS         3   /* safety stock = avg daily sales x 3   */
#define SALES_WINDOW_DAYS  30   /* average is taken over last 30 days   */
#define NEAR_EXPIRY_DAYS    7   /* default "near expiry" window         */
#define DEAD_STOCK_DAYS    30   /* no sale for 30 days = dead stock     */

/* ------------------------------------------------------------------ */
/* Structures                                                          */
/* ------------------------------------------------------------------ */
typedef struct {
    int day;
    int month;
    int year;
} Date;

typedef struct {
    int    id;
    char   name[NAME_LEN];
    char   category[CAT_LEN];
    double unitPrice;
    char   supplier[SUP_LEN];
    int    reorderLevel;
    int    leadTimeDays;
} Product;

typedef struct {
    int  batchId;
    int  productId;
    int  quantity;
    Date expiry;     /* nested Date structure */
    Date received;   /* nested Date structure */
} Batch;

typedef struct {
    int    saleId;
    int    productId;
    int    quantity;
    double unitPrice;  /* price at the moment of sale */
    Date   date;
} Sale;

typedef struct {
    Product products[MAX_PRODUCTS];
    int     productCount;
    Batch   batches[MAX_BATCHES];
    int     batchCount;
    Sale    sales[MAX_SALES];
    int     saleCount;
    int     nextProductId;
    int     nextBatchId;
    int     nextSaleId;
    Date    today;          /* system date, or a simulated date */
} Warehouse;

/* ------------------------------------------------------------------ */
/* date.c - date validation and comparison logic                       */
/* ------------------------------------------------------------------ */
int  isLeapYear(int year);
int  daysInMonth(int month, int year);
int  isValidDate(Date d);
int  compareDates(Date a, Date b);          /* <0, 0, >0 */
long dateToDays(Date d);                    /* days since 01-01-1900 */
Date daysToDate(long days);
Date addDays(Date d, int n);
int  daysBetween(Date from, Date to);       /* to - from, in days */
Date getSystemDate(void);
int  parseDate(const char *text, Date *out);
void formatDate(Date d, char *buf);         /* buf >= 11 chars */

/* ------------------------------------------------------------------ */
/* utils.c - input validation and string helpers                       */
/* ------------------------------------------------------------------ */
void   trim(char *s);
void   readLine(const char *prompt, char *buf, int size);
void   readText(const char *prompt, char *buf, int size);
int    readInt(const char *prompt, int min, int max);
int    readIntDefault(const char *prompt, int min, int max, int def);
double readDouble(const char *prompt, double min, double max);
double readDoubleDefault(const char *prompt, double min, double max, double def);
Date   readDate(const char *prompt);
Date   readDateDefault(const char *prompt, Date def);
int    readYesNo(const char *prompt);
int    compareIgnoreCase(const char *a, const char *b);
int    containsIgnoreCase(const char *haystack, const char *needle);
void   printLine(char c, int n);
void   printTitle(const char *title);
void   pauseScreen(void);

/* ------------------------------------------------------------------ */
/* product.c - Member 1: registration, categorization, search, sort    */
/* ------------------------------------------------------------------ */
int         findProductIndexById(const Warehouse *w, int id); /* binary search */
Product    *findProductById(Warehouse *w, int id);
const char *getProductName(const Warehouse *w, int id);
void registerProduct(Warehouse *w);
void updateProduct(Warehouse *w);
void deleteProduct(Warehouse *w);
void listProducts(const Warehouse *w);
void listCategories(const Warehouse *w);
void searchProductsMenu(Warehouse *w);
void sortProductsMenu(const Warehouse *w);
void printProductHeader(void);
void printProductRow(const Warehouse *w, const Product *p);

/* ------------------------------------------------------------------ */
/* inventory.c - Member 2: transactions, expiry, stock validation      */
/* ------------------------------------------------------------------ */
int  isBatchExpired(const Warehouse *w, const Batch *b);
int  getCurrentStock(const Warehouse *w, int productId);
int  getExpiredStock(const Warehouse *w, int productId);
int  getEarliestExpiry(const Warehouse *w, int productId, Date *out);
int  consumeStockFEFO(Warehouse *w, int productId, int quantity);
void stockIn(Warehouse *w);
void stockOutMenu(Warehouse *w);
void listBatches(const Warehouse *w);
void lowStockAlert(const Warehouse *w);
void nearExpiryAlert(const Warehouse *w);
void expiredAlert(const Warehouse *w);
void disposeExpiredBatches(Warehouse *w);
int  countLowStock(const Warehouse *w);
int  countNearExpiry(const Warehouse *w, int days);
int  countExpiredBatches(const Warehouse *w);
void removeEmptyBatches(Warehouse *w);

/* ------------------------------------------------------------------ */
/* analytics.c - Member 3: sales, restocking, reports                  */
/* ------------------------------------------------------------------ */
void   recordSale(Warehouse *w);
void   viewSalesLog(const Warehouse *w);
double averageDailySales(const Warehouse *w, int productId, int windowDays);
int    recommendedOrderQty(const Warehouse *w, const Product *p,
                           double *avgOut, int *safetyOut);
void   restockReport(const Warehouse *w);
void   restockExplain(Warehouse *w);
void   stockValuationReport(const Warehouse *w);
void   categorySummaryReport(const Warehouse *w);
void   topSellingReport(const Warehouse *w);
void   salesByPeriodReport(const Warehouse *w);
void   abcClassificationReport(const Warehouse *w);
void   deadStockReport(const Warehouse *w);
void   supplierReport(const Warehouse *w);
void   exportCSV(const Warehouse *w);

/* ------------------------------------------------------------------ */
/* storage.c - file persistence and sample data                        */
/* ------------------------------------------------------------------ */
int  loadAll(Warehouse *w);   /* returns 1 if data files were found */
int  saveAll(const Warehouse *w);
void makeDirectory(const char *path);
void generateSampleData(Warehouse *w);

#endif /* WAREHOUSE_H */
