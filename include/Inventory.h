#ifndef INVENTORY_H
#define INVENTORY_H

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include "InventoryItem.h"
#include "Models.h"

enum class SortField {
    None,
    Code,
    Name,
    Category,
    Quantity,
    Price,
    TotalValue
};

enum class Permission {
    ViewDashboard,
    UsePOS,
    ManageProducts,
    DeleteProducts,
    ManageCustomers,
    ManageSuppliers,
    ManagePurchaseOrders,
    RefundSales,
    ManageFinance,
    ViewReports,
    ManageSettings,
    ManageBackups,
    ManageUsers
};

/**
 * Headless commercial Inventory & POS engine backed by a singly linked list
 * for products plus O(1) SKU/Barcode hash-map indexes. Persists atomically
 * via .dat CSV files (NO SQLite dependency) with auto-backup & validated restore.
 */
class Inventory {
private:
    Node* head = nullptr;
    std::unordered_map<std::string, Node*> skuIndex;
    std::unordered_map<std::string, Node*> barcodeIndex;

    std::vector<Supplier> suppliers;
    std::vector<PurchaseOrder> purchaseOrders;
    std::vector<StockTransaction> transactions;
    std::vector<Customer> customers;
    std::vector<CreditLedgerEntry> creditLedger;
    std::vector<Sale> sales;
    std::vector<Expense> expenses;
    std::vector<CashRegisterSession> registerSessions;
    std::vector<UserAccount> users;
    std::vector<AuditEntry> auditLog;
    AppSettings settings;

    int currentUserId = 0; // 0 = CLI / no session
    int nextSupplierId = 1;
    int nextPoId = 1;
    int nextTxId = 1;
    int nextCustomerId = 1;
    int nextCreditId = 1;
    int nextSaleId = 1;
    int nextExpenseId = 1;
    int nextRegisterId = 1;
    int nextUserId = 1;
    int nextAuditId = 1;

public:
    Inventory();
    ~Inventory();

    Inventory(const Inventory&) = delete;
    Inventory& operator=(const Inventory&) = delete;

    // --- Product CRUD (CLI backward-compatible) ---
    bool addItem(const InventoryItem& item, std::string& error);
    bool updateItem(int code, const std::string& newName, int newQuantity, double newPrice, std::string& error);
    bool updateItemFull(const InventoryItem& updated, std::string& error);
    bool updateItemName(int code, const std::string& newName, std::string& error);
    bool adjustQuantity(int code, int quantityChange, std::string& error);
    bool updatePrice(int code, double newPrice, std::string& error);
    bool deleteItem(int code);

    // --- Stock Movements, Multi-Location, Count & Supplier Return ---
    bool recordStockMovement(int code, StockMoveType type, int qty,
                             const std::string& note, const std::string& newLocation, std::string& error);
    bool transferStockBetweenLocations(int code, const std::string& fromLoc, const std::string& toLoc,
                                       int qty, const std::string& note, std::string& error);
    bool returnToSupplier(int code, int qty, const std::string& reason, std::string& error);
    std::vector<StockCountDiscrepancy> computeDiscrepancies(const std::vector<std::pair<int, int>>& counted) const;
    bool applyStockCount(const std::vector<std::pair<int, int>>& counted, const std::string& note, std::string& error);
    bool voidTransaction(int txId, std::string& error);
    bool restoreTransaction(int txId, std::string& error);
    const std::vector<StockTransaction>& getTransactions() const;
    void clearTransactions();
    static std::string stockMoveTypeLabel(StockMoveType type);

    // --- Fast Indexed Searching & Queries ---
    const InventoryItem* findByCode(int code) const;
    const InventoryItem* findByBarcodeOrSku(const std::string& code) const;
    std::vector<InventoryItem> searchByName(const std::string& query, bool exactMatch = false) const;
    std::vector<InventoryItem> search(const std::string& query) const;
    std::vector<InventoryItem> getAllItems() const;
    std::vector<InventoryItem> getSortedItems(SortField field, bool ascending = true) const;
    std::vector<std::string> getCategories() const;
    std::vector<std::string> getAllLocations() const;
    std::vector<InventoryItem> getProductsBySupplier(int supplierId) const;
    std::vector<InventoryItem> getExpiringItems(int daysAhead = 30) const;
    std::vector<InventoryItem> getLowStockItems() const;

    // --- Inventory Valuation ---
    bool isEmpty() const;
    std::size_t getItemCount() const;
    int getTotalUnits() const;
    double getTotalValue() const;
    double getTotalCostValue() const;
    double getPotentialProfit() const;
    std::size_t getLowStockCount(int thresholdOverride = -1) const;
    std::size_t getOutOfStockCount() const;
    bool isItemLowStock(const InventoryItem& item) const;
    static int daysUntilExpiry(const std::string& isoDate);

    // --- Point of Sale (POS) ---
    bool completeSale(const std::vector<SaleItem>& cartItems,
                      int customerId,
                      PaymentMethod method,
                      MoneyCents::Cents discountCents,
                      bool applyTax,
                      MoneyCents::Cents tenderedCents,
                      const std::string& note,
                      Sale& outSale,
                      std::string& error);
    bool refundSale(int saleId, const std::string& reason, std::string& error);
    const std::vector<Sale>& getSales() const;
    const Sale* findSaleById(int id) const;
    std::vector<Sale> getSalesForCustomer(int customerId) const;
    static std::string paymentMethodLabel(PaymentMethod m);

    // --- Customers & Credit Ledger (Dabtara) ---
    const std::vector<Customer>& getCustomers() const;
    const Customer* findCustomerById(int id) const;
    const Customer* findDuplicateCustomer(const std::string& name, const std::string& phone, int excludeId = 0) const;
    bool addCustomer(Customer c, int& outId, std::string& error);
    bool updateCustomer(const Customer& c, std::string& error);
    bool setCustomerArchived(int customerId, bool archived, std::string& error);
    bool recordCustomerCredit(int customerId, MoneyCents::Cents amountCents,
                              const std::string& promiseDate, const std::string& ref, std::string& error);
    bool recordCustomerRepayment(int customerId, MoneyCents::Cents paidCents,
                                 const std::string& method, const std::string& ref,
                                 MoneyCents::PaymentSplit& outSplit, std::string& error);
    bool voidCreditEntry(int entryId, bool voided, std::string& error);
    std::vector<CreditLedgerEntry> getCreditHistoryForCustomer(int customerId) const;
    MoneyCents::Cents getTotalReceivablesCents() const;
    int getOverdueCustomerCount() const;
    static bool isCustomerOverdue(const Customer& c);
    static CustomerTrust evaluateCustomerTrust(const Customer& c);
    static std::string customerTrustLabel(CustomerTrust t);

    // --- Suppliers ---
    const std::vector<Supplier>& getSuppliers() const;
    const Supplier* findSupplierById(int id) const;
    std::string getSupplierName(int id) const;
    bool addSupplier(Supplier supplier, int& outId, std::string& error);
    bool updateSupplier(const Supplier& supplier, std::string& error);
    bool deleteSupplier(int id, std::string& error);
    std::size_t getOpenPoCountForSupplier(int supplierId) const;
    std::size_t getProductCountForSupplier(int supplierId) const;

    // --- Purchase Orders (with partial receiving & auto-reorder) ---
    const std::vector<PurchaseOrder>& getPurchaseOrders() const;
    const PurchaseOrder* findPurchaseOrderById(int id) const;
    bool createPurchaseOrder(int supplierId, const std::vector<PurchaseOrderItem>& items,
                             const std::string& note, int& outId, std::string& error);
    int autoCreateReorderPOs(std::string& error);
    bool receivePurchaseOrderItem(int poId, int itemCode, int receiveQty,
                                  const std::string& note, std::string& error);
    bool receiveAllPendingPurchaseOrder(int poId, std::string& error);
    bool cancelPurchaseOrder(int poId, std::string& error);
    static std::string poStatusLabel(POStatus status);
    static std::string formatPoOrderSms(const PurchaseOrder& po, const std::string& businessName, const std::string& supplierName);

    // --- Finance, Expenses & Cash Register ---
    bool addExpense(ExpenseCategory cat, MoneyCents::Cents amountCents,
                    const std::string& method, const std::string& note, std::string& error);
    bool voidExpense(int expenseId, bool voided, std::string& error);
    const std::vector<Expense>& getExpenses() const;
    static std::string expenseCategoryLabel(ExpenseCategory cat);

    bool openCashRegister(MoneyCents::Cents openingCents, const std::string& note, std::string& error);
    bool recordRegisterCashMove(bool isCashIn, MoneyCents::Cents amountCents, const std::string& note, std::string& error);
    bool closeCashRegister(MoneyCents::Cents countedCents, const std::string& note,
                           MoneyCents::Cents& outExpected, MoneyCents::Cents& outVariance, std::string& error);
    const CashRegisterSession* getOpenRegister() const;
    MoneyCents::Cents getExpectedRegisterCashCents() const;
    const std::vector<CashRegisterSession>& getRegisterHistory() const;

    FinancialSummary getFinancialSummary(int lookbackDays) const; // 1=today, 7=week, 30=month
    bool isCashBufferLow(MoneyCents::Cents proposedExpenseCents) const;

    // --- Users, Auth, RBAC & Audit ---
    const std::vector<UserAccount>& getUsers() const;
    const UserAccount* getCurrentUser() const;
    bool login(const std::string& username, const std::string& password, std::string& error);
    void logout();
    bool hasPermission(Permission perm) const;
    bool addUser(const std::string& username, const std::string& fullName,
                 const std::string& password, UserRole role, std::string& error);
    bool resetUserPassword(int userId, const std::string& newPassword, std::string& error);
    bool setUserActive(int userId, bool active, std::string& error);
    const std::vector<AuditEntry>& getAuditLog() const;
    void recordAudit(const std::string& action, const std::string& detail);
    static std::string roleLabel(UserRole role);

    // --- Settings ---
    const AppSettings& getSettings() const;
    void setSettings(const AppSettings& newSettings);

    // --- Atomic Persistence, CSV Import & Auto Backup/Restore ---
    bool saveToFile(const std::string& filename, std::string& error) const;
    bool loadFromFile(const std::string& filename, std::string& error);
    bool saveAllData(const std::string& productsFile, std::string& error) const;
    bool loadAllData(const std::string& productsFile, std::string& error);

    bool importProductsCsv(const std::string& filename, int& importedCount, int& skippedCount, std::string& error);
    bool exportTransactionsCsv(const std::string& filename, std::string& error) const;
    bool createBackup(const std::string& backupRootDir, std::string& outBackupFolder, std::string& error, int maxKeep = 10) const;
    bool validateBackupFolder(const std::string& backupFolder, std::string& error) const;
    bool restoreBackup(const std::string& backupFolder, const std::string& productsFile, std::string& error);

private:
    void clear();
    void rebuildIndexes();
    void indexNode(Node* node);
    void unindexNode(Node* node);
    void ensureDefaultAdmin();
    Node* findNodeByCode(int code) const;
    void fillDefaults(InventoryItem& item) const;
    void syncLocationStockTotal(InventoryItem& item) const;
    void recomputeCustomerDebt(int customerId);
    std::string activeActorName() const;
    void addTransactionInternal(int code, const std::string& name, StockMoveType type,
                                int delta, int balanceAfter, double unitPrice, const std::string& note);
    static bool validateName(const std::string& name, std::string& error);
    static std::string toLowerCopy(const std::string& text);
    static std::string currentTimestamp();
    static std::string currentDateIso();

    bool saveSuppliers(const std::string& filename, std::string& error) const;
    bool loadSuppliers(const std::string& filename);
    bool saveTransactions(const std::string& filename, std::string& error) const;
    bool loadTransactions(const std::string& filename);
    bool savePurchaseOrders(const std::string& filename, std::string& error) const;
    bool loadPurchaseOrders(const std::string& filename);
    bool saveCustomers(const std::string& filename, std::string& error) const;
    bool loadCustomers(const std::string& filename);
    bool saveCreditLedger(const std::string& filename, std::string& error) const;
    bool loadCreditLedger(const std::string& filename);
    bool saveSales(const std::string& filename, std::string& error) const;
    bool loadSales(const std::string& filename);
    bool saveExpenses(const std::string& filename, std::string& error) const;
    bool loadExpenses(const std::string& filename);
    bool saveRegisters(const std::string& filename, std::string& error) const;
    bool loadRegisters(const std::string& filename);
    bool saveUsers(const std::string& filename, std::string& error) const;
    bool loadUsers(const std::string& filename);
    bool saveAudit(const std::string& filename, std::string& error) const;
    bool loadAudit(const std::string& filename);
    bool saveSettings(const std::string& filename, std::string& error) const;
    bool loadSettings(const std::string& filename);
};

#endif // INVENTORY_H
