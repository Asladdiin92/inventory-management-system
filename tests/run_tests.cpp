#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

#include "Inventory.h"
#include "MoneyCents.h"
#include "ReportsAndBarcode.h"

namespace fs = std::filesystem;

namespace {

int g_passed = 0;

void check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "FAIL: " << msg << '\n';
        std::exit(1);
    }
    g_passed++;
}

void testMoneyAndHashing() {
    check(MoneyCents::fromDouble(123.45) == 12345, "MoneyCents fromDouble");
    check(MoneyCents::percentOf(100000, 15.0) == 15000, "MoneyCents 15% VAT");
    check(MoneyCents::formatWithCurrency("ETB", 1433424) == "ETB 14,334.24", "MoneyCents ETB format");

    const auto sp = MoneyCents::calculatePaymentSplit(50000, 35000);
    check(sp.appliedCents == 35000 && sp.changeToReturnCents == 15000 && sp.remainingDebtCents == 0,
          "Overpayment change split");

    // Standard SHA-256 empty string vector
    check(SecurityUtil::sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "SHA-256 test vector");
    check(SecurityUtil::hashPassword("s1", "abc") != SecurityUtil::hashPassword("s2", "abc"),
          "Salted hash differs by salt");
    check(SecurityUtil::normalizeEthiopianPhone("+251 911-223344") == "0911223344",
          "Ethiopian phone normalization");
    check(SecurityUtil::normalizeNameKey("Mu'az") == SecurityUtil::normalizeNameKey("muaz"),
          "Name normalization");
}

void testPosCustomersCreditAndRefund() {
    Inventory inv;
    std::string err;
    AppSettings cfg = inv.getSettings();
    cfg.taxRatePct = 15.0;
    cfg.currency = "ETB";
    inv.setSettings(cfg);

    InventoryItem p{101, "Laptop", 10, 1000.0, "LAP-101", "Tech", "", "pcs", 700.0, 0, 3, "BAR101", "", "Main Store", "B1", {{"Main Store", 6}, {"Warehouse A", 4}}};
    check(inv.addItem(p, err), "Add product");
    check(inv.findByBarcodeOrSku("bar101") != nullptr, "Indexed barcode lookup");
    check(inv.findByBarcodeOrSku("LAP-101") != nullptr, "Indexed SKU lookup");

    // Multi-location transfer
    check(inv.transferStockBetweenLocations(101, "Main Store", "Warehouse A", 2, "Move", err), "Location transfer");
    check(inv.findByCode(101)->quantity == 10, "Total qty preserved after transfer");

    // Customer duplicate guard
    int c1 = 0, c2 = 0;
    check(inv.addCustomer({0, "Mu'az Ali", "+251911223344", "Bole", ""}, c1, err), "Add customer");
    check(inv.findDuplicateCustomer("Muaz Ali", "0911223344") != nullptr, "Duplicate guard matches normalized phone & name");

    // Cash POS checkout with discount + 15% tax + change
    Sale sale;
    const std::vector<SaleItem> cart = {{101, "Laptop", "pcs", 2, 100000, 0, false}};
    check(inv.completeSale(cart, 0, PaymentMethod::Cash, 10000, true, 250000, "Test", sale, err), "Cash sale checkout");
    // Subtotal 2000, disc 100 => 1900 + 15% tax (285) = 2185 => change 315
    check(sale.subtotalCents == 200000 && sale.discountCents == 10000 && sale.taxCents == 28500 && sale.totalCents == 218500 && sale.changeCents == 31500,
          "Exact santim discount/tax/change math");
    check(inv.findByCode(101)->quantity == 8, "Stock deducted after sale");
    check(sale.cogsCents == 140000 && !sale.profitIsEstimate, "Exact COGS tracked");

    // Credit sale
    Sale cSale;
    check(inv.completeSale({{101, "Laptop", "pcs", 1, 100000, 0, false}}, c1, PaymentMethod::Credit, 0, false, 0, "", cSale, err), "Credit sale");
    check(inv.findCustomerById(c1)->debtCents == 100000, "Customer debt updated");
    check(!inv.setCustomerArchived(c1, true, err), "Cannot archive customer with unpaid debt");

    // Repayment with overpayment
    MoneyCents::PaymentSplit sp;
    check(inv.recordCustomerRepayment(c1, 120000, "Cash", "Paid", sp, err), "Repayment");
    check(sp.appliedCents == 100000 && sp.changeToReturnCents == 20000 && inv.findCustomerById(c1)->debtCents == 0,
          "Debt cleared with exact change");
    check(inv.setCustomerArchived(c1, true, err), "Archive allowed at 0 debt");

    // Refund restores stock
    check(inv.refundSale(sale.id, "Defective", err), "Refund sale");
    check(inv.findByCode(101)->quantity == 9, "Stock restored after refund");
    (void)c2;
}

void testRbacPoFinanceAndBackup() {
    Inventory inv;
    std::string err;
    check(inv.login("admin", "admin123", err), "Default admin login");
    check(inv.hasPermission(Permission::ManageUsers), "Admin can manage users");
    check(inv.addUser("cash1", "Ali Cashier", "pass1234", UserRole::Cashier, err), "Create cashier");
    inv.logout();
    check(inv.login("cash1", "pass1234", err), "Cashier login");
    check(inv.hasPermission(Permission::UsePOS) && !inv.hasPermission(Permission::ManageUsers) && !inv.hasPermission(Permission::DeleteProducts),
          "Cashier RBAC restrictions");
    inv.logout();
    check(inv.login("admin", "admin123", err), "Admin re-login");

    // Partial PO receiving
    int s1 = 0, poId = 0;
    inv.addSupplier({0, "TechHub", "Dawit", "0911", "", "", "Merkato"}, s1, err);
    inv.addItem({201, "Mouse", 2, 500.0, "MOU-201", "Peripherals", "", "pcs", 300.0, s1, 5, "BAR201", "", "Main Store", "L1", {}}, err);
    check(inv.createPurchaseOrder(s1, {{201, "Mouse", 10, 0, 300.0}}, "Restock", poId, err), "Create PO");
    check(inv.receivePurchaseOrderItem(poId, 201, 4, "First batch", err), "Partial receive");
    check(inv.findPurchaseOrderById(poId)->status == POStatus::Partial && inv.findByCode(201)->quantity == 6,
          "PO transitions to Partial and updates stock");
    check(inv.receivePurchaseOrderItem(poId, 201, 6, "Rest", err), "Complete receive");
    check(inv.findPurchaseOrderById(poId)->status == POStatus::Received && inv.findByCode(201)->quantity == 12,
          "PO transitions to Received");

    // Physical stock count discrepancy
    const auto disc = inv.computeDiscrepancies({{201, 10}});
    check(disc.size() == 1 && disc[0].variance == -2, "Discrepancy variance detected");
    check(inv.applyStockCount({{201, 10}}, "Audit", err) && inv.findByCode(201)->quantity == 10, "Stock count applied");

    // Cash register open / sale / expense / close
    check(inv.openCashRegister(500000, "AM", err), "Open register");
    Sale s;
    check(inv.completeSale({{201, "Mouse", "pcs", 2, 50000, 0, false}}, 0, PaymentMethod::Cash, 0, false, 100000, "", s, err), "Register cash sale");
    check(inv.addExpense(ExpenseCategory::Transport, 20000, "Cash", "Taxi", err), "Cash expense");
    check(inv.getExpectedRegisterCashCents() == 580000, "Expected register cash: 5000 + 1000 - 200 = 5800");
    MoneyCents::Cents exp = 0, var = 0;
    check(inv.closeCashRegister(575000, "PM", exp, var, err) && var == -5000, "Register variance -50 ETB");

    // Atomic save + backup + restore
    const fs::path tmpDir = fs::temp_directory_path() / "invento_test_suite";
    fs::remove_all(tmpDir);
    fs::create_directories(tmpDir);
    const std::string dataFile = (tmpDir / "inventory.dat").string();
    check(inv.saveAllData(dataFile, err), "Atomic saveAllData");
    std::string bkFolder;
    check(inv.createBackup((tmpDir / "backups").string(), bkFolder, err), "Create backup");

    Inventory loaded;
    check(loaded.loadAllData(dataFile, err), "Load all data back");
    check(loaded.findByCode(201)->quantity == 8 && loaded.getSales().size() == 1 && loaded.getCustomers().empty(),
          "Round-trip persistence intact");

    // Report generation
    check(ReportsAndBarcode::generateThermalReceiptHtml(loaded, s, 58, (tmpDir / "r58.html").string(), err), "58mm receipt");
    check(ReportsAndBarcode::generateThermalReceiptHtml(loaded, s, 80, (tmpDir / "r80.html").string(), err), "80mm receipt");
    check(ReportsAndBarcode::generateInvoiceHtml(loaded, s, (tmpDir / "inv.html").string(), err), "A4 invoice");
    check(ReportsAndBarcode::generateFinancialReportHtml(loaded, 30, (tmpDir / "fin.html").string(), err), "Financial report");
    fs::remove_all(tmpDir);
}

} // namespace

int main() {
    testMoneyAndHashing();
    testPosCustomersCreditAndRefund();
    testRbacPoFinanceAndBackup();
    std::cout << "ALL " << g_passed << " BUSINESS-LOGIC ASSERTIONS PASSED!\n";
    return 0;
}
