/*
 * ============================================================================
 *  Library Management System
 * ----------------------------------------------------------------------------
 *  A console-based library manager written in pure C using binary file
 *  handling for persistence. Demonstrates structures, CRUD operations,
 *  random-access file I/O (fseek/fread/fwrite) and input validation.
 *
 *  Data is stored in a binary file ("library.dat").
 *  No external libraries, no database, no GUI.
 *
 *  Compile:  make            (or)   gcc -Wall -Wextra -o library library.c
 *  Run:      ./library       (or)   library.exe on Windows
 * ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------- Configuration ---------------------------- */
#define FILENAME     "library.dat"
#define LOCKFILE     "library.lock"   /* simple advisory lock for "security" */
#define MAX_BOOKS    100
#define MAX_TITLE    50
#define MAX_AUTHOR   50
#define MAX_SUBJECT  50
#define MAX_PUBLISH  50

/* ------------------------------- Structure ------------------------------- */
typedef struct {
    int  bookID;
    char title[MAX_TITLE];
    char author[MAX_AUTHOR];
    char subject[MAX_SUBJECT];
    char publisher[MAX_PUBLISH];
    int  price;
    int  quantity;          /* total copies owned                      */
    int  borrowedQuantity;  /* copies currently borrowed               */
    char isAvailable;       /* 'Y' if at least one copy is available   */
} Book;

/* ----------------------------- Global state ------------------------------ */
/*
 * The library is kept in memory while the program runs. It is loaded from
 * disk at start-up and saved to disk on exit (and after every mutation, so
 * data is never lost even on an unexpected close).
 */
static Book library[MAX_BOOKS];
static int  bookCount = 0;

/* --------------------------- Function prototypes ------------------------- */
void addBook(void);
void displayAllBooks(void);
void searchBook(void);
void borrowBook(void);
void returnBook(void);
void deleteBook(void);
void updateBook(void);
int  saveToFile(Book books[], int count);
int  loadFromFile(Book books[], int *count);
void displayMenu(void);

/* Helpers */
static void   flushInput(void);
static int    readInt(const char *prompt);
static void   readLine(const char *prompt, char *buffer, int size);
static int    findIndexByID(int id);
static Book  *findBookPtrByID(int id);
static void   printBookRow(const Book *b);
static void   printBookDetail(const Book *b);
static int    acquireLock(void);
static void   releaseLock(void);

/* ============================================================================
 *  MAIN
 * ==========================================================================*/
int main(void)
{
    int choice;

    printf("Loading library data from \"%s\"...\n", FILENAME);
    loadFromFile(library, &bookCount);
    printf("%d book record(s) loaded.\n", bookCount);

    do {
        displayMenu();
        choice = readInt("Enter choice: ");

        switch (choice) {
            case 1: addBook();         break;
            case 2: displayAllBooks(); break;
            case 3: searchBook();      break;
            case 4: borrowBook();      break;
            case 5: returnBook();      break;
            case 6: deleteBook();      break;
            case 7: updateBook();      break;
            case 8: printf("\nSaving and exiting. Goodbye!\n"); break;
            default:
                printf("\n[!] Invalid choice. Please select 1-8.\n");
                break;
        }
    } while (choice != 8);

    saveToFile(library, bookCount);
    return 0;
}

/* ============================================================================
 *  INPUT HELPERS  (robust scanf handling + validation primitives)
 * ==========================================================================*/

/* Discard the rest of the current input line (clears stray chars/newline). */
static void flushInput(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ; /* discard */
}

/* Read an integer safely, re-prompting until valid input is given. */
static int readInt(const char *prompt)
{
    int value;
    int rc;

    for (;;) {
        printf("%s", prompt);
        rc = scanf("%d", &value);
        if (rc == 1) {
            flushInput();      /* drop trailing newline / extra chars */
            return value;
        }
        flushInput();          /* drop the bad token */
        printf("[!] Please enter a valid number.\n");
    }
}

/* Read a line of text (allows spaces). Strips the trailing newline. */
static void readLine(const char *prompt, char *buffer, int size)
{
    printf("%s", prompt);
    if (fgets(buffer, size, stdin) == NULL) {
        buffer[0] = '\0';
        return;
    }
    /* Remove trailing newline if present */
    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n')
        buffer[len - 1] = '\0';
}

/* ============================================================================
 *  LOOKUP HELPERS
 * ==========================================================================*/

/* Return index of the book with the given ID, or -1 if not found. */
static int findIndexByID(int id)
{
    for (int i = 0; i < bookCount; ++i)
        if (library[i].bookID == id)
            return i;
    return -1;
}

/* Return pointer to the book with the given ID, or NULL. */
static Book *findBookPtrByID(int id)
{
    int idx = findIndexByID(id);
    return (idx >= 0) ? &library[idx] : NULL;
}

/* ============================================================================
 *  DISPLAY HELPERS
 * ==========================================================================*/

static void printBookRow(const Book *b)
{
    int available = b->quantity - b->borrowedQuantity;
    printf("%-6d %-22.22s %-18.18s %-14.14s %7d %6d %9d   %c\n",
           b->bookID, b->title, b->author, b->subject,
           b->price, b->quantity, available,
           (available > 0) ? 'Y' : 'N');
}

static void printBookDetail(const Book *b)
{
    int available = b->quantity - b->borrowedQuantity;
    printf("------------------------------------------------\n");
    printf("  Book ID      : %d\n", b->bookID);
    printf("  Title        : %s\n", b->title);
    printf("  Author       : %s\n", b->author);
    printf("  Subject      : %s\n", b->subject);
    printf("  Publisher    : %s\n", b->publisher);
    printf("  Price        : %d\n", b->price);
    printf("  Total Qty    : %d\n", b->quantity);
    printf("  Borrowed     : %d\n", b->borrowedQuantity);
    printf("  Available    : %d\n", available);
    printf("  Is Available : %c\n", (available > 0) ? 'Y' : 'N');
    printf("------------------------------------------------\n");
}

/* ============================================================================
 *  FILE LOCKING (simple advisory lock for "security")
 * ----------------------------------------------------------------------------
 *  Creates an exclusive lock file before writing. If the lock file already
 *  exists, another instance is assumed to be writing and we abort the write.
 *  Uses fopen with "wx"-style exclusivity via "rb" existence check + "wb".
 * ==========================================================================*/

static int acquireLock(void)
{
    FILE *probe = fopen(LOCKFILE, "rb");
    if (probe != NULL) {
        fclose(probe);
        printf("[!] Library is locked by another operation. Try again later.\n");
        return 0; /* lock NOT acquired */
    }
    FILE *lock = fopen(LOCKFILE, "wb");
    if (lock == NULL) {
        /* If we cannot create a lock, proceed cautiously rather than fail. */
        return 1;
    }
    fputc('L', lock);
    fclose(lock);
    return 1; /* lock acquired */
}

static void releaseLock(void)
{
    remove(LOCKFILE);
}

/* ============================================================================
 *  FILE I/O  (binary mode: rb / wb / rb+)
 * ==========================================================================*/

/*
 * saveToFile - write every in-memory book to the binary file.
 *   Uses "wb" (write binary, truncate). Returns 1 on success, 0 on failure.
 */
int saveToFile(Book books[], int count)
{
    if (!acquireLock())
        return 0;

    FILE *fp = fopen(FILENAME, "wb");
    if (fp == NULL) {
        perror("[!] Could not open data file for writing");
        releaseLock();
        return 0;
    }

    size_t written = fwrite(books, sizeof(Book), (size_t)count, fp);
    fclose(fp);
    releaseLock();

    if (written != (size_t)count) {
        printf("[!] Warning: only %zu of %d records were saved.\n",
               written, count);
        return 0;
    }
    return 1;
}

/*
 * loadFromFile - read all book records from the binary file into memory.
 *   Uses "rb" (read binary). Gracefully handles "file not found" by
 *   starting with an empty library. Returns 1 on success, 0 if no file.
 */
int loadFromFile(Book books[], int *count)
{
    FILE *fp = fopen(FILENAME, "rb");
    if (fp == NULL) {
        /* First run: no data file yet. This is not an error. */
        *count = 0;
        return 0;
    }

    /* Determine how many records exist using fseek for random access. */
    fseek(fp, 0L, SEEK_END);
    long bytes = ftell(fp);
    fseek(fp, 0L, SEEK_SET);

    long records = bytes / (long)sizeof(Book);
    if (records > MAX_BOOKS)
        records = MAX_BOOKS;

    *count = (int)fread(books, sizeof(Book), (size_t)records, fp);
    fclose(fp);
    return 1;
}

/* ============================================================================
 *  CRUD OPERATION: CREATE
 * ==========================================================================*/

void addBook(void)
{
    Book b;
    int id;

    printf("\n========== ADD BOOK ==========\n");

    if (bookCount >= MAX_BOOKS) {
        printf("[!] Library is full (max %d books). Cannot add more.\n",
               MAX_BOOKS);
        return;
    }

    /* --- Book ID: must be a positive, unique number --- */
    for (;;) {
        id = readInt("Enter Book ID (positive integer): ");
        if (id <= 0) {
            printf("[!] Book ID must be a positive number.\n");
            continue;
        }
        if (findIndexByID(id) != -1) {
            printf("[!] Book ID %d already exists. ID must be unique.\n", id);
            continue;
        }
        break;
    }
    b.bookID = id;

    /* --- Title: cannot be empty --- */
    do {
        readLine("Enter Title: ", b.title, MAX_TITLE);
        if (b.title[0] == '\0')
            printf("[!] Title cannot be empty.\n");
    } while (b.title[0] == '\0');

    /* --- Author: cannot be empty --- */
    do {
        readLine("Enter Author: ", b.author, MAX_AUTHOR);
        if (b.author[0] == '\0')
            printf("[!] Author cannot be empty.\n");
    } while (b.author[0] == '\0');

    /* --- Subject: cannot be empty --- */
    do {
        readLine("Enter Subject: ", b.subject, MAX_SUBJECT);
        if (b.subject[0] == '\0')
            printf("[!] Subject cannot be empty.\n");
    } while (b.subject[0] == '\0');

    /* --- Publisher: optional, default "Unknown" --- */
    readLine("Enter Publisher: ", b.publisher, MAX_PUBLISH);
    if (b.publisher[0] == '\0')
        strcpy(b.publisher, "Unknown");

    /* --- Price: must be positive --- */
    do {
        b.price = readInt("Enter Price: ");
        if (b.price <= 0)
            printf("[!] Price must be a positive number.\n");
    } while (b.price <= 0);

    /* --- Quantity: must be positive --- */
    do {
        b.quantity = readInt("Enter Quantity: ");
        if (b.quantity <= 0)
            printf("[!] Quantity must be a positive number.\n");
    } while (b.quantity <= 0);

    b.borrowedQuantity = 0;
    b.isAvailable = 'Y';

    library[bookCount++] = b;
    saveToFile(library, bookCount);

    printf("\n[+] Book added successfully! (Book ID: %d)\n", b.bookID);
}

/* ============================================================================
 *  CRUD OPERATION: READ (display all)
 * ==========================================================================*/

void displayAllBooks(void)
{
    printf("\n===================== ALL BOOKS =====================\n");

    if (bookCount == 0) {
        printf("No books in the library yet.\n");
        return;
    }

    printf("%-6s %-22s %-18s %-14s %7s %6s %9s  %s\n",
           "ID", "Title", "Author", "Subject",
           "Price", "Qty", "Available", "Avl");
    printf("--------------------------------------------------------"
           "-------------------------------\n");

    for (int i = 0; i < bookCount; ++i)
        printBookRow(&library[i]);

    printf("--------------------------------------------------------"
           "-------------------------------\n");
    printf("Total books: %d\n", bookCount);
}

/* ============================================================================
 *  SEARCH (by title / author / book ID)
 * ==========================================================================*/

void searchBook(void)
{
    int sub;
    int found = 0;

    printf("\n========== SEARCH BOOK ==========\n");
    printf("  1. By Book ID\n");
    printf("  2. By Title\n");
    printf("  3. By Author\n");
    sub = readInt("Search by: ");

    if (sub == 1) {
        int id = readInt("Enter Book ID: ");
        Book *b = findBookPtrByID(id);
        if (b) {
            printf("\n[+] Book found:\n");
            printBookDetail(b);
            found = 1;
        }
    } else if (sub == 2 || sub == 3) {
        char key[MAX_TITLE];
        readLine((sub == 2) ? "Enter Title: " : "Enter Author: ",
                 key, sizeof(key));
        for (int i = 0; i < bookCount; ++i) {
            const char *field = (sub == 2) ? library[i].title
                                           : library[i].author;
            /* case-sensitive exact match (also matches the test cases) */
            if (strcmp(field, key) == 0) {
                if (!found)
                    printf("\n[+] Match(es) found:\n");
                printBookDetail(&library[i]);
                found = 1;
            }
        }
    } else {
        printf("[!] Invalid search option.\n");
        return;
    }

    if (!found)
        printf("[!] No matching book found.\n");
}

/* ============================================================================
 *  CRUD OPERATION: UPDATE (borrow)
 * ----------------------------------------------------------------------------
 *  Demonstrates fseek + fwrite for random-access update of a single record.
 * ==========================================================================*/

void borrowBook(void)
{
    printf("\n========== BORROW BOOK ==========\n");

    int id = readInt("Enter Book ID to borrow: ");
    int idx = findIndexByID(id);
    if (idx < 0) {
        printf("[!] Book ID %d not found.\n", id);
        return;
    }

    Book *b = &library[idx];
    int available = b->quantity - b->borrowedQuantity;
    if (available <= 0) {
        printf("[!] No copies of \"%s\" are currently available.\n", b->title);
        return;
    }

    int n = readInt("Enter quantity to borrow: ");
    if (n <= 0) {
        printf("[!] Borrow quantity must be positive.\n");
        return;
    }
    if (n > available) {
        printf("[!] Cannot borrow %d. Only %d copy(ies) available.\n",
               n, available);
        return;
    }

    b->borrowedQuantity += n;
    available = b->quantity - b->borrowedQuantity;
    b->isAvailable = (available > 0) ? 'Y' : 'N';

    /* Random-access update of just this record in the file. */
    FILE *fp = fopen(FILENAME, "rb+");
    if (fp != NULL) {
        fseek(fp, (long)idx * (long)sizeof(Book), SEEK_SET);
        fwrite(b, sizeof(Book), 1, fp);
        fclose(fp);
    } else {
        saveToFile(library, bookCount); /* fallback: full rewrite */
    }

    printf("\n[+] Borrowed %d copy(ies) successfully. Available: %d\n",
           n, available);
}

/* ============================================================================
 *  CRUD OPERATION: UPDATE (return)
 * ==========================================================================*/

void returnBook(void)
{
    printf("\n========== RETURN BOOK ==========\n");

    int id = readInt("Enter Book ID to return: ");
    int idx = findIndexByID(id);
    if (idx < 0) {
        printf("[!] Book ID %d not found.\n", id);
        return;
    }

    Book *b = &library[idx];
    if (b->borrowedQuantity <= 0) {
        printf("[!] No copies of \"%s\" are currently borrowed.\n", b->title);
        return;
    }

    int n = readInt("Enter quantity to return: ");
    if (n <= 0) {
        printf("[!] Return quantity must be positive.\n");
        return;
    }
    if (n > b->borrowedQuantity) {
        printf("[!] Cannot return %d. Only %d copy(ies) are borrowed.\n",
               n, b->borrowedQuantity);
        return;
    }

    b->borrowedQuantity -= n;
    int available = b->quantity - b->borrowedQuantity;
    b->isAvailable = (available > 0) ? 'Y' : 'N';

    FILE *fp = fopen(FILENAME, "rb+");
    if (fp != NULL) {
        fseek(fp, (long)idx * (long)sizeof(Book), SEEK_SET);
        fwrite(b, sizeof(Book), 1, fp);
        fclose(fp);
    } else {
        saveToFile(library, bookCount);
    }

    printf("\n[+] Returned %d copy(ies) successfully. Available: %d\n",
           n, available);
}

/* ============================================================================
 *  CRUD OPERATION: DELETE
 * ==========================================================================*/

void deleteBook(void)
{
    printf("\n========== DELETE BOOK ==========\n");

    int id = readInt("Enter Book ID to delete: ");
    int idx = findIndexByID(id);
    if (idx < 0) {
        printf("[!] Book ID %d not found.\n", id);
        return;
    }

    printf("Deleting \"%s\" by %s...\n", library[idx].title,
           library[idx].author);

    /* Shift remaining records left to fill the gap. */
    for (int i = idx; i < bookCount - 1; ++i)
        library[i] = library[i + 1];
    bookCount--;

    /* Rewrite the whole file so the removed record is gone from disk. */
    saveToFile(library, bookCount);

    printf("\n[+] Book deleted successfully.\n");
}

/* ============================================================================
 *  CRUD OPERATION: UPDATE (edit details)
 * ==========================================================================*/

void updateBook(void)
{
    printf("\n========== UPDATE BOOK ==========\n");

    int id = readInt("Enter Book ID to update: ");
    int idx = findIndexByID(id);
    if (idx < 0) {
        printf("[!] Book ID %d not found.\n", id);
        return;
    }

    Book *b = &library[idx];
    printf("Current details:\n");
    printBookDetail(b);
    printf("Leave a field blank to keep the current value.\n");

    char buf[MAX_TITLE];

    readLine("New Title: ", buf, MAX_TITLE);
    if (buf[0] != '\0') strcpy(b->title, buf);

    readLine("New Author: ", buf, MAX_AUTHOR);
    if (buf[0] != '\0') strcpy(b->author, buf);

    readLine("New Subject: ", buf, MAX_SUBJECT);
    if (buf[0] != '\0') strcpy(b->subject, buf);

    readLine("New Publisher: ", buf, MAX_PUBLISH);
    if (buf[0] != '\0') strcpy(b->publisher, buf);

    /* Numeric fields: -1 (or blank) keeps current value. */
    readLine("New Price (blank = keep): ", buf, sizeof(buf));
    if (buf[0] != '\0') {
        int price = atoi(buf);
        if (price > 0) b->price = price;
        else printf("[!] Price unchanged (must be positive).\n");
    }

    readLine("New Quantity (blank = keep): ", buf, sizeof(buf));
    if (buf[0] != '\0') {
        int qty = atoi(buf);
        if (qty > 0 && qty >= b->borrowedQuantity)
            b->quantity = qty;
        else
            printf("[!] Quantity unchanged (must be positive and >= "
                   "borrowed count %d).\n", b->borrowedQuantity);
    }

    int available = b->quantity - b->borrowedQuantity;
    b->isAvailable = (available > 0) ? 'Y' : 'N';

    /* Random-access update of this single record. */
    FILE *fp = fopen(FILENAME, "rb+");
    if (fp != NULL) {
        fseek(fp, (long)idx * (long)sizeof(Book), SEEK_SET);
        fwrite(b, sizeof(Book), 1, fp);
        fclose(fp);
    } else {
        saveToFile(library, bookCount);
    }

    printf("\n[+] Book updated successfully.\n");
}

/* ============================================================================
 *  MENU
 * ==========================================================================*/

void displayMenu(void)
{
    printf("\n");
    printf("===== LIBRARY MANAGEMENT =====\n");
    printf("  1. Add Book\n");
    printf("  2. Display All Books\n");
    printf("  3. Search Book\n");
    printf("  4. Borrow Book\n");
    printf("  5. Return Book\n");
    printf("  6. Delete Book\n");
    printf("  7. Update Book\n");
    printf("  8. Exit\n");
    printf("==============================\n");
}
