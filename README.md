# Inventory Management System (C++17 — CLI + Complete Native Win32 ERP Suite)

A complete, modular **Inventory Management System** built in modern **C++17** with **zero external GUI frameworks**. It combines a **singly linked list** product engine, **POS checkout**, **customers & credit ledger**, **suppliers**, **purchase orders**, **finance & cash register**, **Code 39 barcodes**, **role-based auth**, **CSV/PDF reports**, and **backup/restore** inside a sleek native **Win32 + GDI+** desktop interface (default currency **ETB**, configurable in Settings) alongside the classic console CLI.

---

## Download & Install (Windows — No Dev Tools Needed)

Go to the [**GitHub Releases**](https://github.com/Asladdiin92/inventory-management-system/releases) page and download:
- **`Inventory-Management-Setup-v1.0.0.exe`** — Recommended Windows installer (creates Start Menu / optional Desktop shortcuts, uninstaller, and preserves business data safely in `%LOCALAPPDATA%\InventoStore\`).
- **`Inventory-Management-Portable-v1.0.0.zip`** — No-installation portable edition (stores data locally in `data\`).
- **`SHA256SUMS.txt`** — SHA-256 checksums for download verification.

See [docs/USER_GUIDE.md](docs/USER_GUIDE.md) for setup, data safety, shortcuts, and first login (`admin` / `admin123`), and [docs/RELEASE_GUIDE.md](docs/RELEASE_GUIDE.md) for automated tag releases, code signing, and upgrade checklists.

---

## App Screenshots & Walkthrough

### 1. Login & Role-Based Access
Secure login screen powered by **salted SHA-256** password hashing. Supports **Admin**, **Manager**, and **Cashier** accounts with role-based permissions and user activity auditing. Default first-run login: `admin` / `admin123`.

![Login Screen](docs/screenshots/login.png)

### 2. Dashboard
At-a-glance overview of **Stock Value**, **Potential Profit & Margin**, **Total Products**, and **Low / Out-of-Stock Alerts**. Includes an interactive **Inventory Value by Product** bar chart, normalized **Stock Status** donut chart, **Low Stock Alerts** with quick **Restock** buttons, and a **Recent Stock Movements** feed.

![Dashboard Overview](docs/screenshots/dashboard.png)

### 3. Point of Sale (POS Checkout)
Fast dual-pane checkout workflow supporting **live product search and USB barcode scanning** (`Enter` adds directly to the cart), multi-item shopping cart, discounts, toggleable **VAT/tax**, payment channels (**Cash**, **Telebirr**, **CBE Birr**, **Bank Transfer**, **Credit**, **Other**), tendered/change calculation, invoice numbering (`INV-YYYY-XXXX`), **58mm/80mm thermal receipts**, **A4 PDF invoices**, and **Sales History** with refund/cancel rollback.

![POS Checkout](docs/screenshots/pos.png)

### 4. Inventory Management
Full product table with **pagination**, status filter tabs (`All`, `In Stock`, `Low Stock`, `Out of Stock`, `Expiring`), category & supplier filters, sorting, **SKU & Code 39 barcode indexing**, **cost vs. selling price**, **batch & expiry tracking**, **multi-location stock & transfers**, **physical stock count discrepancy checks**, **return-to-supplier**, and **CSV Import/Export**.

![Inventory Management](docs/screenshots/inventory.png)

### 5. Customers & Credit Ledger
Manages customer profiles with normalized **Ethiopian phone & name duplicate protection**, **Active / Cleared / Archived** views, credit sales & repayment tracking, **overpayment change (`Deebii`) calculation**, reliability **trust badges** (`New`, `Reliable`, `Mixed`, `Late Risk`), overdue warnings, and archive protection while a customer still owes money.

![Customers and Credit Ledger](docs/screenshots/customers.png)

### 6. Suppliers & Regional Wholesale Hubs
Tracks vendors, contact details, regional wholesale hubs (e.g., `Merkato`, `Dire Dawa`, `Harar`), clickable **Products Supplied** pills to filter inventory by vendor, and live **Open POs** counters.

![Suppliers Management](docs/screenshots/suppliers.png)

### 7. Purchase Orders
Create multi-item Purchase Orders linked to suppliers, generate **Auto-Reorder POs** for low-stock items, receive **partial or full** deliveries (automatically updating stock and logging `PO Receive` transactions), **Copy Order SMS** text to clipboard, or cancel pending orders.

![Purchase Orders](docs/screenshots/purchase-orders.png)

### 8. Stock Transactions Audit Log
Filterable history of every stock change (`Receive`, `Sale`, `Damaged`, `Returned`, `Transfer`, `PO Receive`, `Stock Count`, `Supplier Return`, `Refund`) with timestamps, quantity delta, running balance, value, and notes, plus one-click CSV export.

![Transactions Log](docs/screenshots/transactions.png)

### 9. Finance & Cash Register
Tracks **Today / 7-Day / 30-Day** **Total Sales**, **COGS**, **Gross Profit** *(marked `Estimate` when any item lacks cost price)*, **Operating Expenses** (with a **20% cash-buffer warning**), and **Net Profit**. Includes **Cash Register** shift open, cash in/out, closing variance reconciliation, and a live **Payment Channel Breakdown** (`Cash`, `Telebirr`, `CBE Birr`, `Bank Transfer`, `Credit`).

![Finance and Cash Register](docs/screenshots/finance.png)

### 10. Analytics & Printable Reports
Valuation breakdown chart (`Top 10 Products`), **Low-Stock & Reorder** cost table, **Expiry Alerts** (≤ 30 days highlighted in red), and one-click exports for **Print / Save PDF Reports** and **CSV spreadsheets**.

![Analytics and Reports](docs/screenshots/analytics.png)

### 11. Settings, Users & Data Protection
Configure **Business Name**, **Currency** (`ETB` default), **VAT/Tax %**, **Default Min Stock**, **Reorder Target**, and **Monthly Fixed Cost**. Includes **Auto-Save**, timestamped **Create Backup / Restore Backup**, **Load Demo Suite**, **Users & Roles** management, and **User Activity Audit Log**.

![Settings and Backup](docs/screenshots/settings.png)

---

## Key Technical Highlights (No SQLite Required)
- **Exact Minor-Unit Money Math (`MoneyCents`):** Integer `long long` *santim* arithmetic eliminates floating-point drift across POS totals, tax, discounts, credit balances, and profit.
- **Fast `O(1)` Indexing:** `std::unordered_map` indexes for instant SKU & barcode lookup.
- **Atomic File Persistence:** Writes all `.dat` files via `.tmp` → flush → rename to prevent corruption on unexpected shutdowns, keeping full backward compatibility with legacy `inventory.dat` files.
- **Automated Backups & Safe Storage:** Installed mode stores business data in `%LOCALAPPDATA%\InventoStore\` (preserved across upgrades/uninstalls); portable mode uses `<app>\data\`.
- **Self-Contained Security:** Salted FIPS 180-4 **SHA-256** password hashing with zero external crypto dependencies.
- **Automated Tests:** 53 business-logic assertions in [tests/run_tests.cpp](tests/run_tests.cpp) executed on every push and release tag in GitHub Actions.

---

## Project Structure

```text
inventory-management-system/
├── .github/workflows/
│   ├── ci.yml                # Automated build & unit tests on push/PR
│   └── release.yml           # Builds installer, portable ZIP & SHA256SUMS on v* tags
├── docs/
│   ├── screenshots/          # README application screenshots
│   ├── USER_GUIDE.md         # End-user installation & workflow guide
│   └── RELEASE_GUIDE.md      # Release, signing & upgrade checklist
├── include/
│   ├── MoneyCents.h          # Integer santim math, SHA-256, phone norm, atomic I/O
│   ├── InventoryItem.h       # Extended product, multi-location & linked-list Node
│   ├── Models.h              # Customer, Credit, Sale, PO, Expense, Register, User, Audit
│   ├── Inventory.h           # Headless ERP engine declaration
│   └── ReportsAndBarcode.h   # Code 39 barcode, thermal receipt, invoice & report API
├── src/
│   ├── Inventory.cpp         # Linked list, indexed lookups, POS, RBAC, finance, backups
│   ├── ReportsAndBarcode.cpp # Code 39 renderer, PrintDlgW labels & HTML/PDF reports
│   ├── main.cpp              # Console CLI (all 7 classic menu options)
│   └── gui_main.cpp          # Modern native Win32 + GDI+ desktop suite
├── tests/
│   └── run_tests.cpp         # Automated business-logic unit test suite
├── installer/
│   └── setup.iss             # Inno Setup 6 Windows installer script
├── resources/
│   ├── app.ico               # Multi-resolution application icon (16–256 px)
│   ├── app.manifest          # Common Controls v6, DPI & long-path awareness
│   ├── app.rc                # Icon, manifest & VERSIONINFO (1.0.0.0)
│   └── default-settings.dat  # Default configuration template for new installs
├── CMakeLists.txt
├── Makefile
├── .gitignore
└── README.md
```

---

## Build & Run (Windows / MinGW-w64)

### Option 1: CMake (recommended)
```powershell
cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release "-DAPP_VERSION=1.0.0"
cmake --build build
.\build\inventory_tests.exe
.\build\inventory-gui.exe
```

### Option 2: Direct `g++` + `windres`
```powershell
New-Item -ItemType Directory -Force resources\no-default-manifest | Out-Null
New-Item -ItemType File -Force resources\no-default-manifest\default-manifest.o | Out-Null
windres resources/app.rc -O coff -o resources/app.o
g++ -std=c++17 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -mwindows -Iinclude -Bresources/no-default-manifest/ src/gui_main.cpp src/Inventory.cpp src/ReportsAndBarcode.cpp resources/app.o -o inventory-gui.exe -static -static-libgcc -static-libstdc++ -lgdiplus -lole32 -lshell32 -lcomctl32 -lcomdlg32 -lgdi32 -luser32
.\inventory-gui.exe
```

---

## Keyboard Shortcuts (GUI)
- `Ctrl+K` Open POS Checkout | `Ctrl+N` Add New Product | `Ctrl+F` Search / Scan Barcode
- `Ctrl+S` Save All Atomically | `Ctrl+B` Create Backup Now | `Esc` Clear Search

---

## Author

**Asladdiin Abduqaadir** — [GitHub @Asladdiin92](https://github.com/Asladdiin92)
