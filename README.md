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

## Core Features

### 1. Advanced Product Management
- Unique **Item Code**, **SKU**, **Product Name**, **Category**, **Unit of Measure**, **Description**, and **Location**.
- Separate **Cost Price** and **Selling Price** for live **profit margin & valuation** calculation.
- Per-product **Minimum Stock Level** and optional **Expiry Date** (`YYYY-MM-DD`).
- Linked **Supplier** and **Code 39 Barcode** (auto-generated or custom).

### 2. Stock In / Stock Out & Transaction History
- Record **Receive Stock (+)**, **Sales (-)**, **Damaged / Lost (-)**, **Customer Returns (+)**, **Location Transfers**, **Manual Adjustments**, and **PO Receipts**.
- Automatically updates stock quantities and prevents negative stock.
- Full filterable **Transactions** audit log persisted in `transactions.dat` with CSV export.

### 3. Supplier Management
- Add, edit, and delete suppliers with contact person, phone, email, and address (`suppliers.dat`).
- Shows live counts of **Products Supplied** (click to filter inventory!) and **Open Purchase Orders**.

### 4. Purchase Orders (Multi-Item)
- Create multi-product Purchase Orders linked to suppliers (`purchase_orders.dat`).
- Track **Pending**, **Partial**, **Received**, and **Cancelled** status.
- **Receive All** automatically increments stock and logs `PO Receive` transactions.

### 5. Barcode Management (Code 39)
- Generates **real, scannable Code 39 barcodes** with business name, SKU, and price (`ETB` or configured currency).
- Native Windows **Print Label** dialog (`PrintDlgW`).
- **USB Barcode Scanner Ready:** scan into the top search bar (`Ctrl+F`) + `Enter` to jump straight to the matching product.

### 6. Analytics, Reports & Data Protection
- Dashboard KPIs (**Stock Value**, **Potential Profit**, **Total Products**, **Low/Out Alerts**), interactive hover bar chart, and normalized donut chart.
- **Analytics & Reports:** Valuation cost vs. revenue vs. profit, Top 10 chart, **Expiry Alerts** (≤ 30 days), **Low-Stock Reorder Report**, CSV exports, and **Print / Save as PDF** styled HTML report.
- **Data Protection:** **Auto-Save**, **Manual Backup** (timestamped snapshots in `backups/`), **Restore Backup**, and **CSV Import** (supports legacy 4-column and full 14-column formats).
- **Settings:** Configure **Business Name**, **Currency** (`ETB` default), **Default Min Stock**, **Reorder Target**, and **Auto-Save**.

---

## Project Structure

```text
inventory-management-system/
├── include/
│   ├── InventoryItem.h       # Extended product & linked-list Node structs
│   ├── Models.h              # Supplier, PurchaseOrder, StockTransaction, AppSettings
│   ├── Inventory.h           # Headless ERP engine declaration
│   └── ReportsAndBarcode.h   # Code 39 barcode & HTML/PDF report API
├── src/
│   ├── Inventory.cpp         # Linked list, RFC-4180 CSV I/O, CRUD, POs, backups
│   ├── ReportsAndBarcode.cpp # Code 39 renderer, PrintDlgW labels & HTML report
│   ├── main.cpp              # Console CLI (all 7 classic menu options)
│   └── gui_main.cpp          # 7-page native Win32 + GDI+ desktop suite
├── resources/
│   ├── app.manifest          # Common Controls v6, DPI & long-path awareness
│   └── app.rc                # Manifest & version info (2.0.0.0)
├── CMakeLists.txt
├── Makefile
├── .gitignore
└── README.md
```

---

## Build & Run (Windows / MinGW-w64)

### Option 1: CMake (recommended)
```powershell
cmake -B build -G "MinGW Makefiles"
cmake --build build
.\build\inventory-gui.exe
```

### Option 2: Direct `g++` + `windres`
```powershell
New-Item -ItemType Directory -Force resources\no-default-manifest | Out-Null
New-Item -ItemType File -Force resources\no-default-manifest\default-manifest.o | Out-Null
windres resources/app.rc -O coff -o resources/app.o
g++ -std=c++17 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -mwindows -Iinclude -Bresources/no-default-manifest/ src/gui_main.cpp src/Inventory.cpp src/ReportsAndBarcode.cpp resources/app.o -o inventory-gui.exe -lgdiplus -lole32 -lshell32 -lcomctl32 -lcomdlg32 -lgdi32 -luser32
.\inventory-gui.exe
```

**Console CLI:**
```powershell
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/main.cpp src/Inventory.cpp src/ReportsAndBarcode.cpp -o inventory.exe
.\inventory.exe
```

---

## Keyboard Shortcuts (GUI)
- `Ctrl+N` Add Product | `F2` / `Enter` Edit Selected | `Ctrl+Q` Stock Move | `Ctrl+P` Barcode Label
- `Ctrl+F` Search / Scan Barcode | `Del` Delete Selected | `Esc` Clear Search
- `Ctrl+S` Save All | `Ctrl+B` Create Backup | `Ctrl+E` Export CSV | `Ctrl+O` Open Data File

---

## Author

**Asladdiin Abduqaadir** — [GitHub @Asladdiin92](https://github.com/Asladdiin92)
