# Library Management System (C)

A console-based **Library Management System** written in pure C. It uses
**binary file handling** for persistent storage and demonstrates structures,
full **CRUD** operations, random-access file I/O (`fseek`/`fread`/`fwrite`),
input validation, and a simple file-locking mechanism.

> No external libraries · No database · No GUI — only `stdio.h`,
> `stdlib.h`, and `string.h`.

---

## Features

| # | Operation         | Description                                            |
|---|-------------------|--------------------------------------------------------|
| 1 | Add Book          | Add a new book (validates unique ID, positive price/qty) |
| 2 | Display All Books | Tabular listing of every book                          |
| 3 | Search Book       | Search by Book ID, Title, or Author                    |
| 4 | Borrow Book       | Decrease availability; cannot exceed available copies  |
| 5 | Return Book       | Increase availability back                             |
| 6 | Delete Book       | Remove a book from the library                         |
| 7 | Update Book       | Modify any field of an existing book                   |
| 8 | Exit              | Save and quit                                          |

---

## Data Model

```c
typedef struct {
    int  bookID;
    char title[50];
    char author[50];
    char subject[50];
    char publisher[50];
    int  price;
    int  quantity;          // total copies owned
    int  borrowedQuantity;  // copies currently borrowed
    char isAvailable;       // 'Y' if at least one copy is available
} Book;
```

Records are stored back-to-back in the binary file **`library.dat`**.
Because each `Book` is a fixed size, any record can be updated in place using
`fseek(fp, index * sizeof(Book), SEEK_SET)` followed by `fwrite`.

---

## File Handling

| Concept            | Where it is used                                            |
|--------------------|-------------------------------------------------------------|
| `fopen` (`wb`)     | `saveToFile()` — truncate & write all records               |
| `fopen` (`rb`)     | `loadFromFile()` — read all records at start-up             |
| `fopen` (`rb+`)    | `borrowBook` / `returnBook` / `updateBook` — in-place update|
| `fseek` / `ftell`  | Counting records and random-access record updates           |
| `fread` / `fwrite` | Reading and writing the `Book` structs                      |
| `fclose`           | Closing the file after every operation                      |
| File locking       | `library.lock` advisory lock guards writes                  |
| Error handling     | Missing `library.dat` is treated as an empty library        |

---

## Build & Run

### Using Make

```bash
make            # compile -> ./library (or library.exe on Windows)
make run        # compile and run
make clean      # remove the executable
make cleandata  # remove library.dat and library.lock
```

### Manual compilation

```bash
gcc -Wall -Wextra -std=c11 -o library library.c
./library            # Windows:  library.exe
```

---

## Example Session

```
===== LIBRARY MANAGEMENT =====
  1. Add Book
  ...
  8. Exit
==============================
Enter choice: 1

========== ADD BOOK ==========
Enter Book ID (positive integer): 101
Enter Title: C Programming
Enter Author: Grande
Enter Subject: Programming
Enter Publisher: PHI
Enter Price: 500
Enter Quantity: 5

[+] Book added successfully! (Book ID: 101)
```

Borrowing:

```
Enter choice: 4
Enter Book ID to borrow: 101
Enter quantity to borrow: 2

[+] Borrowed 2 copy(ies) successfully. Available: 3
```

Searching by title:

```
Enter choice: 3
Search by: 2
Enter Title: C Programming

[+] Match(es) found:
  Book ID      : 101
  Author       : Grande
  Available    : 3
```

---

## Input Validation

- **Book ID** must be a positive integer and **unique**.
- **Price** and **Quantity** must be **positive** numbers.
- **Title, Author, Subject** cannot be empty.
- **Borrow quantity** cannot exceed the number of available copies.
- Non-numeric input at numeric prompts is rejected and re-prompted.

---

## Persistence

All data is saved to `library.dat` after each mutating operation **and** on
exit. Close the program and reopen it — your books are still there.

---

## Project Files

| File          | Purpose                                  |
|---------------|------------------------------------------|
| `library.c`   | Complete source code                     |
| `library.dat` | Binary data file (created automatically) |
| `Makefile`    | Build script                             |
| `README.md`   | This documentation                       |
