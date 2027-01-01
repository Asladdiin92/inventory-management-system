# User Guide — Inventory Management System

Welcome to **Inventory Management System** (Desktop Suite & CLI). No C++, GCC, CMake, or developer tools are needed to run the application.

---

## 1. Installation Options

### Option A: Windows Installer (Recommended)
1. Download `Inventory-Management-Setup-vX.Y.Z.exe` from the **GitHub Releases** page.
2. Double-click the installer and follow the wizard.
   - Choose per-user install (no admin needed) or all-users install.
   - Optionally enable the **Desktop shortcut**.
3. Launch **Inventory Management System** from the Start Menu or Desktop.

> **Note about Windows SmartScreen:** If the release is unsigned, Windows may display *"Windows protected your PC"*. Verify the file checksum against `SHA256SUMS.txt` on the Releases page, then click **More info → Run anyway**.

### Option B: Portable Version (No Installation)
1. Download `Inventory-Management-Portable-vX.Y.Z.zip`.
2. Extract the folder anywhere (e.g., Desktop or a USB drive).
3. Run `inventory-gui.exe`.
   - Because `portable.flag` is present beside the executable, all data stays self-contained inside the `data\` subfolder next to the app.

---

## 2. First Login
- **Default Admin Username:** `admin`
- **Default Admin Password:** `admin123`
- Go to **Admin & Data → Users & Roles** right after signing in to reset the admin password and add **Manager** or **Cashier** accounts.

To quickly explore all features with sample records, open **Admin & Data → Backup & Demo → Load Complete Demo Suite**.

---

## 3. Where Your Business Data Is Stored (Data Safety)
- **Installed version:** `%LOCALAPPDATA%\InventoStore\`
  - Data files: `inventory.dat`, `customers.dat`, `credit_ledger.dat`, `sales.dat`, `suppliers.dat`, `purchase_orders.dat`, `transactions.dat`, `expenses.dat`, `registers.dat`, `users.dat`, `audit.dat`, `settings.dat`.
  - Automatic & manual backups: `%LOCALAPPDATA%\InventoStore\backups\`
  - Exported PDF/HTML/CSV reports & receipts: `%LOCALAPPDATA%\InventoStore\reports\`
- **Portable version:** `<PortableFolder>\data\`

**Upgrading or uninstalling the app never deletes your business data or backups.** When you install a newer version, the installer also creates a `backups\pre_upgrade_YYYYMMDD_HHMMSS\` snapshot automatically.

---

## 4. Verifying Your Download (`SHA256SUMS.txt`)
In Windows PowerShell:
```powershell
Get-FileHash .\Inventory-Management-Setup-v1.0.0.exe -Algorithm SHA256
```
Compare the output hash against the matching line in `SHA256SUMS.txt` from the same GitHub Release.

---

## 5. Key Workflows & Shortcuts
- **POS Checkout (`Ctrl+K`):** Search or scan a barcode (`Enter` adds to cart), set discount/VAT, choose **Cash / Telebirr / CBE Birr / Bank Transfer / Credit**, complete sale, and print **58mm / 80mm thermal receipts** or **A4 Invoices**.
- **Customers & Credit:** Duplicate phone/name guard, credit sales, repayments with overpayment change (`Deebii`), trust badges, and archive protection while balance > 0.
- **Inventory (`Ctrl+N` Add, `Ctrl+F` Search/Scan):** Multi-location stock & transfers, batch/expiry tracking, physical stock count discrepancy report, return-to-supplier, and Code 39 barcode printing.
- **Purchase Orders:** Create orders, receive partial or full deliveries, auto-reorder low stock grouped by supplier, and **Copy SMS** order text.
- **Finance & Cash Register:** Daily / Weekly / Monthly reports, COGS/gross/net profit (`Estimate` shown if any sold item lacks cost price), operating expenses with 20% cash-buffer warning, and register open/close reconciliation.
- **Backups (`Ctrl+B`):** Automatic backup on every login (keeps latest 15) + manual backup & validated restore under **Admin & Data**.

---

## 6. Keyboard Shortcuts
| Shortcut | Action |
| :--- | :--- |
| `Ctrl+K` | Open POS Checkout |
| `Ctrl+N` | Add New Product |
| `Ctrl+F` | Focus Search / Barcode Scan |
| `Ctrl+S` | Save All Data Atomically |
| `Ctrl+B` | Create Backup Now |
| `Esc` | Clear Search |
