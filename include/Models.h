#ifndef MODELS_H
#define MODELS_H

#include <string>
#include <vector>

#include "MoneyCents.h"

/**
 * Types of stock movement recorded in the transaction history.
 */
enum class StockMoveType {
    Receive,
    Sale,
    Damaged,
    Returned,
    Transfer,
    Adjustment,
    PurchaseReceive,
    StockCount,
    SupplierReturn,
    Refund
};

struct StockTransaction {
    int id = 0;
    std::string timestamp;
    int itemCode = 0;
    std::string itemName;
    StockMoveType type = StockMoveType::Adjustment;
    int quantityChange = 0;
    int balanceAfter = 0;
    double unitPrice = 0.0;
    std::string note;
    bool isVoided = false;
    std::string actor = "admin";
};

struct Supplier {
    int id = 0;
    std::string name;
    std::string contactPerson;
    std::string phone;
    std::string email;
    std::string address;
    std::string hub;                 // Regional wholesale hub (e.g. Merkato, Harar, Dire Dawa)
};

struct PurchaseOrderItem {
    int itemCode = 0;
    std::string itemName;
    int orderedQty = 0;
    int receivedQty = 0;
    double unitCost = 0.0;
};

enum class POStatus {
    Pending,
    Partial,
    Received,
    Cancelled
};

struct PurchaseOrder {
    int id = 0;
    std::string orderNumber;
    int supplierId = 0;
    std::string orderDate;
    POStatus status = POStatus::Pending;
    std::vector<PurchaseOrderItem> items;
    std::string note;
};

// --- Customers & Credit Ledger (Dabtara) ---
enum class CustomerTrust {
    New,
    Reliable,
    Mixed,
    LateRisk
};

struct Customer {
    int id = 0;
    std::string name;
    std::string phone;
    std::string address;
    std::string notes;
    MoneyCents::Cents debtCents = 0; // Derived from credit ledger
    std::string promiseDate;         // Optional YYYY-MM-DD
    int onTimeCount = 0;
    int lateCount = 0;
    bool isArchived = false;
};

enum class CreditEntryType {
    CreditSale,
    Repayment,
    RefundCredit
};

struct CreditLedgerEntry {
    int id = 0;
    int customerId = 0;
    std::string timestamp;
    CreditEntryType type = CreditEntryType::CreditSale;
    MoneyCents::Cents amountCents = 0;
    MoneyCents::Cents balanceAfterCents = 0;
    std::string paymentMethod = "Cash";
    std::string reference;           // Invoice # or note
    bool isVoided = false;
    std::string actor = "admin";
};

// --- Point of Sale (POS) ---
enum class PaymentMethod {
    Cash,
    Telebirr,
    CbeBirr,
    BankTransfer,
    Credit,
    Other
};

struct SaleItem {
    int itemCode = 0;
    std::string itemName;
    std::string unit = "pcs";
    int quantity = 0;
    MoneyCents::Cents unitPriceCents = 0;
    MoneyCents::Cents unitCostCents = 0; // For truthful COGS
    bool hasCost = false;
};

struct Sale {
    int id = 0;
    std::string invoiceNumber;       // INV-2027-0001
    std::string timestamp;
    std::string dayKey;              // YYYY-MM-DD
    int customerId = 0;              // 0 = Walk-in customer
    std::string customerName;
    std::vector<SaleItem> items;
    MoneyCents::Cents subtotalCents = 0;
    MoneyCents::Cents discountCents = 0;
    MoneyCents::Cents taxCents = 0;
    MoneyCents::Cents totalCents = 0;
    MoneyCents::Cents tenderedCents = 0;
    MoneyCents::Cents changeCents = 0;
    MoneyCents::Cents cogsCents = 0;
    bool profitIsEstimate = false;   // True if any sold item lacked costPrice
    PaymentMethod paymentMethod = PaymentMethod::Cash;
    bool isRefunded = false;
    std::string cashier = "admin";
    std::string note;
};

// --- Financial Management & Cash Register ---
enum class ExpenseCategory {
    Rent,
    Transport,
    Utilities,
    Salaries,
    Maintenance,
    Other
};

struct Expense {
    int id = 0;
    std::string timestamp;
    std::string dayKey;              // YYYY-MM-DD
    ExpenseCategory category = ExpenseCategory::Other;
    MoneyCents::Cents amountCents = 0;
    std::string paymentMethod = "Cash";
    std::string note;
    bool isVoided = false;
    std::string actor = "admin";
};

struct CashRegisterSession {
    int id = 0;
    std::string dayKey;
    std::string openedAt;
    std::string closedAt;
    bool isOpen = false;
    MoneyCents::Cents openingBalanceCents = 0;
    MoneyCents::Cents manualCashInCents = 0;
    MoneyCents::Cents manualCashOutCents = 0;
    MoneyCents::Cents countedClosingCents = 0;
    std::string openedBy;
    std::string closedBy;
    std::string note;
};

struct FinancialSummary {
    int saleCount = 0;
    MoneyCents::Cents totalSalesCents = 0;
    MoneyCents::Cents cashSalesCents = 0;
    MoneyCents::Cents telebirrSalesCents = 0;
    MoneyCents::Cents cbeSalesCents = 0;
    MoneyCents::Cents bankSalesCents = 0;
    MoneyCents::Cents creditSalesCents = 0;
    MoneyCents::Cents otherSalesCents = 0;
    MoneyCents::Cents creditRepaymentsCents = 0;
    MoneyCents::Cents cogsCents = 0;
    MoneyCents::Cents grossProfitCents = 0;
    MoneyCents::Cents operatingExpensesCents = 0;
    MoneyCents::Cents purchaseExpensesCents = 0;
    MoneyCents::Cents netProfitCents = 0;
    bool profitIsEstimate = false;
    MoneyCents::Cents dailyBreakEvenTargetCents = 0;
};

// --- Users, Roles & Audit ---
enum class UserRole {
    Admin,
    Manager,
    Cashier
};

struct UserAccount {
    int id = 0;
    std::string username;
    std::string fullName;
    std::string salt;
    std::string passwordHash;        // Salted SHA-256 hex
    UserRole role = UserRole::Cashier;
    bool active = true;
};

struct AuditEntry {
    int id = 0;
    std::string timestamp;
    std::string username;
    std::string role;
    std::string action;
    std::string detail;
};

// --- Discrepancy row for Physical Stock Count ---
struct StockCountDiscrepancy {
    int itemCode = 0;
    std::string sku;
    std::string itemName;
    int systemQty = 0;
    int countedQty = 0;
    int variance = 0;                // counted - system
    MoneyCents::Cents costImpactCents = 0;
};

struct AppSettings {
    std::string businessName = "Invento Store";
    std::string businessAddress = "Addis Ababa, Ethiopia";
    std::string businessPhone = "+251-911-000000";
    std::string currency = "ETB";
    double taxRatePct = 0.0;         // e.g. 15.0 for VAT (0% default for small kiosks)
    int defaultMinStock = 5;
    int defaultReorderTarget = 15;
    MoneyCents::Cents monthlyFixedCostCents = 0;
    bool autoSave = true;
};

#endif // MODELS_H
