#include "Inventory.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>

namespace {

namespace fs = std::filesystem;

std::string trimCopy(const std::string& value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    const std::size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string stripNewlines(std::string value) {
    for (char& ch : value) if (ch == '\r' || ch == '\n') ch = ' ';
    return value;
}

std::string escapeCsv(const std::string& raw) {
    const std::string s = stripNewlines(raw);
    if (s.find_first_of(",\"") == std::string::npos) return s;
    std::string out = "\"";
    for (char ch : s) {
        if (ch == '"') out += "\"\"";
        else out.push_back(ch);
    }
    out.push_back('"');
    return out;
}

std::vector<std::string> parseCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string cur;
    bool inQ = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (inQ) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') { cur.push_back('"'); ++i; }
                else inQ = false;
            } else cur.push_back(ch);
        } else {
            if (ch == '"') inQ = true;
            else if (ch == ',') { fields.push_back(cur); cur.clear(); }
            else cur.push_back(ch);
        }
    }
    fields.push_back(cur);
    return fields;
}

std::string siblingDataPath(const std::string& productsFile, const std::string& filename) {
    const fs::path p(productsFile);
    return p.has_parent_path() ? (p.parent_path() / filename).string() : filename;
}

bool parseIntSafe(const std::string& text, int& outVal) {
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t idx = 0;
        const long long v = std::stoll(t, &idx);
        if (idx != t.size() || v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) return false;
        outVal = static_cast<int>(v);
        return true;
    } catch (...) { return false; }
}

bool parseLongLongSafe(const std::string& text, long long& outVal) {
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t idx = 0;
        const long long v = std::stoll(t, &idx);
        if (idx != t.size()) return false;
        outVal = v;
        return true;
    } catch (...) { return false; }
}

bool parseDoubleSafe(const std::string& text, double& outVal) {
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t idx = 0;
        const double v = std::stod(t, &idx);
        if (idx != t.size()) return false;
        outVal = v;
        return true;
    } catch (...) { return false; }
}

std::string sanitizeBarcodeToken(const std::string& raw) {
    std::string out;
    for (unsigned char ch : raw) {
        if (std::isalnum(ch) || ch == '-' || ch == '.') out.push_back(static_cast<char>(std::toupper(ch)));
    }
    return out;
}

std::string encodeLocations(const std::vector<LocationStock>& locs) {
    std::string out;
    for (std::size_t i = 0; i < locs.size(); ++i) {
        if (i > 0) out.push_back(';');
        std::string nm = locs[i].location;
        for (char& c : nm) if (c == ';' || c == ':' || c == ',') c = ' ';
        out += nm + ":" + std::to_string(locs[i].quantity);
    }
    return out;
}

std::vector<LocationStock> decodeLocations(const std::string& raw) {
    std::vector<LocationStock> out;
    std::size_t start = 0;
    while (start < raw.size()) {
        std::size_t end = raw.find(';', start);
        if (end == std::string::npos) end = raw.size();
        const std::string part = raw.substr(start, end - start);
        const std::size_t colon = part.rfind(':');
        if (colon != std::string::npos) {
            int q = 0;
            if (parseIntSafe(part.substr(colon + 1), q) && q >= 0) {
                const std::string nm = trimCopy(part.substr(0, colon));
                if (!nm.empty()) out.push_back({nm, q});
            }
        }
        start = end + 1;
    }
    return out;
}

std::string dateDaysAgoIso(int daysAgo) {
    std::time_t now = std::time(nullptr);
    now -= static_cast<std::time_t>(daysAgo) * 86400;
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char buf[16]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tmBuf);
    return buf;
}

} // namespace

Inventory::Inventory() {
    ensureDefaultAdmin();
}

Inventory::~Inventory() {
    clear();
}

void Inventory::clear() {
    skuIndex.clear();
    barcodeIndex.clear();
    Node* cur = head;
    while (cur != nullptr) {
        Node* nxt = cur->next;
        delete cur;
        cur = nxt;
    }
    head = nullptr;
}

void Inventory::indexNode(Node* node) {
    if (!node) return;
    if (!node->data.sku.empty()) skuIndex[toLowerCopy(node->data.sku)] = node;
    if (!node->data.barcode.empty()) barcodeIndex[toLowerCopy(node->data.barcode)] = node;
}

void Inventory::unindexNode(Node* node) {
    if (!node) return;
    skuIndex.erase(toLowerCopy(node->data.sku));
    barcodeIndex.erase(toLowerCopy(node->data.barcode));
}

void Inventory::rebuildIndexes() {
    skuIndex.clear();
    barcodeIndex.clear();
    Node* cur = head;
    while (cur != nullptr) {
        indexNode(cur);
        cur = cur->next;
    }
}

void Inventory::ensureDefaultAdmin() {
    if (!users.empty()) return;
    UserAccount admin;
    admin.id = nextUserId++;
    admin.username = "admin";
    admin.fullName = "Administrator";
    admin.salt = "inv_salt_admin_1";
    admin.passwordHash = SecurityUtil::hashPassword(admin.salt, "admin123");
    admin.role = UserRole::Admin;
    admin.active = true;
    users.push_back(admin);
}

Node* Inventory::findNodeByCode(int code) const {
    Node* cur = head;
    while (cur != nullptr) {
        if (cur->data.itemCode == code) return cur;
        cur = cur->next;
    }
    return nullptr;
}

bool Inventory::validateName(const std::string& name, std::string& error) {
    if (trimCopy(name).empty()) { error = "Item name cannot be empty."; return false; }
    return true;
}

std::string Inventory::toLowerCopy(const std::string& text) {
    std::string l = text;
    std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return l;
}

std::string Inventory::currentTimestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmBuf);
    return buf;
}

std::string Inventory::currentDateIso() {
    return dateDaysAgoIso(0);
}

std::string Inventory::activeActorName() const {
    if (const UserAccount* u = getCurrentUser()) return u->username;
    return "admin";
}

void Inventory::fillDefaults(InventoryItem& item) const {
    item.itemName = trimCopy(item.itemName);
    item.sku = trimCopy(item.sku);
    if (item.sku.empty()) item.sku = "SKU-" + std::to_string(item.itemCode);
    item.category = trimCopy(item.category);
    if (item.category.empty()) item.category = "General";
    item.unit = trimCopy(item.unit);
    if (item.unit.empty()) item.unit = "pcs";
    item.location = trimCopy(item.location);
    if (item.location.empty()) item.location = "Main Store";
    item.barcode = sanitizeBarcodeToken(trimCopy(item.barcode));
    if (item.barcode.empty()) {
        char buf[32]{};
        std::snprintf(buf, sizeof(buf), "INV%05d", item.itemCode);
        item.barcode = buf;
    }
    if (item.minStockLevel < 0) item.minStockLevel = settings.defaultMinStock;
    if (item.costPrice < 0.0) item.costPrice = 0.0;
    item.expiryDate = trimCopy(item.expiryDate);
    item.batchNumber = trimCopy(item.batchNumber);
    item.description = trimCopy(item.description);

    if (item.locationStocks.empty()) {
        item.locationStocks.push_back({item.location, std::max(0, item.quantity)});
    }
}

void Inventory::syncLocationStockTotal(InventoryItem& item) const {
    if (item.locationStocks.empty()) {
        item.locationStocks.push_back({item.location.empty() ? "Main Store" : item.location, std::max(0, item.quantity)});
        return;
    }
    int sum = 0;
    for (const auto& ls : item.locationStocks) sum += std::max(0, ls.quantity);
    item.quantity = sum;
}

void Inventory::addTransactionInternal(int code, const std::string& name, StockMoveType type,
                                       int delta, int balanceAfter, double unitPrice, const std::string& note) {
    StockTransaction tx;
    tx.id = nextTxId++;
    tx.timestamp = currentTimestamp();
    tx.itemCode = code;
    tx.itemName = name;
    tx.type = type;
    tx.quantityChange = delta;
    tx.balanceAfter = balanceAfter;
    tx.unitPrice = unitPrice;
    tx.note = trimCopy(note);
    tx.actor = activeActorName();
    transactions.insert(transactions.begin(), tx);
    if (transactions.size() > 2000) transactions.resize(2000);
}

std::string Inventory::stockMoveTypeLabel(StockMoveType type) {
    switch (type) {
        case StockMoveType::Receive:         return "Receive";
        case StockMoveType::Sale:            return "Sale";
        case StockMoveType::Damaged:         return "Damaged/Lost";
        case StockMoveType::Returned:        return "Returned";
        case StockMoveType::Transfer:        return "Transfer";
        case StockMoveType::Adjustment:      return "Adjustment";
        case StockMoveType::PurchaseReceive: return "PO Receive";
        case StockMoveType::StockCount:      return "Stock Count";
        case StockMoveType::SupplierReturn:  return "Sup. Return";
        case StockMoveType::Refund:          return "Refund";
    }
    return "Adjustment";
}

std::string Inventory::poStatusLabel(POStatus status) {
    switch (status) {
        case POStatus::Pending:   return "Pending";
        case POStatus::Partial:   return "Partial";
        case POStatus::Received:  return "Received";
        case POStatus::Cancelled: return "Cancelled";
    }
    return "Pending";
}

std::string Inventory::paymentMethodLabel(PaymentMethod m) {
    switch (m) {
        case PaymentMethod::Cash:         return "Cash";
        case PaymentMethod::Telebirr:     return "Telebirr";
        case PaymentMethod::CbeBirr:      return "CBE Birr";
        case PaymentMethod::BankTransfer: return "Bank Transfer";
        case PaymentMethod::Credit:       return "Credit";
        case PaymentMethod::Other:        return "Other";
    }
    return "Cash";
}

std::string Inventory::expenseCategoryLabel(ExpenseCategory cat) {
    switch (cat) {
        case ExpenseCategory::Rent:        return "Shop Rent";
        case ExpenseCategory::Transport:   return "Transport";
        case ExpenseCategory::Utilities:   return "Utilities";
        case ExpenseCategory::Salaries:    return "Salaries";
        case ExpenseCategory::Maintenance: return "Maintenance";
        case ExpenseCategory::Other:       return "Other";
    }
    return "Other";
}

std::string Inventory::customerTrustLabel(CustomerTrust t) {
    switch (t) {
        case CustomerTrust::New:      return "New";
        case CustomerTrust::Reliable: return "Reliable";
        case CustomerTrust::Mixed:    return "Mixed";
        case CustomerTrust::LateRisk: return "Late Risk";
    }
    return "New";
}

std::string Inventory::roleLabel(UserRole role) {
    switch (role) {
        case UserRole::Admin:   return "Admin";
        case UserRole::Manager: return "Manager";
        case UserRole::Cashier: return "Cashier";
    }
    return "Cashier";
}

bool Inventory::isEmpty() const { return head == nullptr; }

// --- PRODUCT CRUD ---
bool Inventory::addItem(const InventoryItem& item, std::string& error) {
    error.clear();
    if (item.itemCode <= 0) { error = "Item code must be a positive integer."; return false; }
    if (findNodeByCode(item.itemCode) != nullptr) {
        error = "An item with code " + std::to_string(item.itemCode) + " already exists.";
        return false;
    }
    if (!validateName(item.itemName, error)) return false;
    if (item.quantity < 0) { error = "Quantity must be non-negative."; return false; }
    if (item.price < 0.0 || item.costPrice < 0.0) { error = "Prices must be non-negative."; return false; }

    InventoryItem validated = item;
    fillDefaults(validated);
    if (skuIndex.find(toLowerCopy(validated.sku)) != skuIndex.end()) {
        error = "SKU '" + validated.sku + "' already exists.";
        return false;
    }

    Node* n = new Node{validated, nullptr};
    if (!head) head = n;
    else {
        Node* c = head;
        while (c->next) c = c->next;
        c->next = n;
    }
    indexNode(n);

    if (validated.quantity > 0) {
        addTransactionInternal(validated.itemCode, validated.itemName, StockMoveType::Receive,
                               validated.quantity, validated.quantity,
                               validated.costPrice > 0.0 ? validated.costPrice : validated.price, "Initial stock");
    }
    recordAudit("ADD_PRODUCT", "#" + std::to_string(validated.itemCode) + " " + validated.itemName);
    return true;
}

bool Inventory::updateItem(int code, const std::string& newName, int newQuantity, double newPrice, std::string& error) {
    const InventoryItem* ex = findByCode(code);
    if (!ex) { error = "Item with code " + std::to_string(code) + " not found."; return false; }
    InventoryItem copy = *ex;
    copy.itemName = newName;
    copy.quantity = newQuantity;
    copy.price = newPrice;
    if (!copy.locationStocks.empty()) copy.locationStocks[0].quantity = newQuantity;
    return updateItemFull(copy, error);
}

bool Inventory::updateItemFull(const InventoryItem& updated, std::string& error) {
    error.clear();
    Node* node = findNodeByCode(updated.itemCode);
    if (!node) { error = "Item not found."; return false; }
    if (!validateName(updated.itemName, error)) return false;
    if (updated.quantity < 0) { error = "Quantity must be non-negative."; return false; }
    if (updated.price < 0.0 || updated.costPrice < 0.0) { error = "Prices must be non-negative."; return false; }

    InventoryItem v = updated;
    if (v.locationStocks.size() <= 1) {
        v.locationStocks.clear();
        v.locationStocks.push_back({v.location.empty() ? "Main Store" : v.location, v.quantity});
    }
    fillDefaults(v);
    if (v.locationStocks.size() == 1) v.locationStocks[0].quantity = v.quantity;

    auto itSku = skuIndex.find(toLowerCopy(v.sku));
    if (itSku != skuIndex.end() && itSku->second != node) {
        error = "SKU '" + v.sku + "' is already used by another product.";
        return false;
    }

    const int diff = v.quantity - node->data.quantity;
    unindexNode(node);
    node->data = v;
    indexNode(node);

    if (diff != 0) {
        addTransactionInternal(v.itemCode, v.itemName, StockMoveType::Adjustment, diff, v.quantity, v.price, "Product edit");
    }
    recordAudit("EDIT_PRODUCT", "#" + std::to_string(v.itemCode) + " " + v.itemName);
    return true;
}

bool Inventory::updateItemName(int code, const std::string& newName, std::string& error) {
    Node* n = findNodeByCode(code);
    if (!n) { error = "Item not found."; return false; }
    if (!validateName(newName, error)) return false;
    n->data.itemName = trimCopy(newName);
    return true;
}

bool Inventory::adjustQuantity(int code, int quantityChange, std::string& error) {
    return recordStockMovement(code, StockMoveType::Adjustment, quantityChange, "Stock adjustment", "", error);
}

bool Inventory::updatePrice(int code, double newPrice, std::string& error) {
    Node* n = findNodeByCode(code);
    if (!n) { error = "Item not found."; return false; }
    if (newPrice < 0.0) { error = "Price must be non-negative."; return false; }
    n->data.price = newPrice;
    return true;
}

bool Inventory::deleteItem(int code) {
    Node* cur = head;
    Node* prev = nullptr;
    while (cur && cur->data.itemCode != code) { prev = cur; cur = cur->next; }
    if (!cur) return false;
    unindexNode(cur);
    const std::string nm = cur->data.itemName;
    if (!prev) head = cur->next;
    else prev->next = cur->next;
    delete cur;
    recordAudit("DELETE_PRODUCT", "#" + std::to_string(code) + " " + nm);
    return true;
}

// --- STOCK MOVEMENTS, MULTI-LOCATION, STOCK COUNT, SUPPLIER RETURN ---
bool Inventory::recordStockMovement(int code, StockMoveType type, int qty,
                                    const std::string& note, const std::string& newLocation, std::string& error) {
    error.clear();
    Node* node = findNodeByCode(code);
    if (!node) { error = "Item not found."; return false; }

    if (type == StockMoveType::Transfer) {
        const std::string fromLoc = node->data.locationStocks.empty() ? node->data.location : node->data.locationStocks[0].location;
        return transferStockBetweenLocations(code, fromLoc, newLocation, qty > 0 ? qty : 1, note, error);
    }

    int delta = qty;
    if (type == StockMoveType::Receive || type == StockMoveType::Returned ||
        type == StockMoveType::PurchaseReceive || type == StockMoveType::Refund) {
        if (qty <= 0) { error = "Quantity must be greater than zero."; return false; }
        delta = qty;
    } else if (type == StockMoveType::Sale || type == StockMoveType::Damaged || type == StockMoveType::SupplierReturn) {
        if (qty <= 0) { error = "Quantity must be greater than zero."; return false; }
        delta = -qty;
    } else if (type != StockMoveType::StockCount && qty == 0) {
        error = "Adjustment quantity cannot be zero.";
        return false;
    }

    const long long updated = static_cast<long long>(node->data.quantity) + delta;
    if (updated < 0) {
        error = "Insufficient stock (available: " + std::to_string(node->data.quantity) + ").";
        return false;
    }

    node->data.quantity = static_cast<int>(updated);
    if (node->data.locationStocks.empty()) {
        node->data.locationStocks.push_back({node->data.location, node->data.quantity});
    } else {
        // Apply delta across locations (first location for additions, drain in order for deductions)
        if (delta >= 0) {
            node->data.locationStocks[0].quantity += delta;
        } else {
            int rem = -delta;
            for (auto& ls : node->data.locationStocks) {
                const int take = std::min(ls.quantity, rem);
                ls.quantity -= take;
                rem -= take;
                if (rem == 0) break;
            }
        }
    }

    const double txPrice = (type == StockMoveType::Receive || type == StockMoveType::PurchaseReceive || type == StockMoveType::SupplierReturn)
                               ? (node->data.costPrice > 0.0 ? node->data.costPrice : node->data.price)
                               : node->data.price;
    addTransactionInternal(code, node->data.itemName, type, delta, node->data.quantity, txPrice, note);
    recordAudit("STOCK_" + stockMoveTypeLabel(type), "#" + std::to_string(code) + " (" + (delta >= 0 ? "+" : "") + std::to_string(delta) + ")");
    return true;
}

bool Inventory::transferStockBetweenLocations(int code, const std::string& fromLocRaw, const std::string& toLocRaw,
                                              int qty, const std::string& note, std::string& error) {
    error.clear();
    Node* node = findNodeByCode(code);
    if (!node) { error = "Item not found."; return false; }
    const std::string fromLoc = trimCopy(fromLocRaw);
    const std::string toLoc = trimCopy(toLocRaw);
    if (fromLoc.empty() || toLoc.empty()) { error = "Source and target locations are required."; return false; }
    if (toLowerCopy(fromLoc) == toLowerCopy(toLoc)) { error = "Source and destination must be different."; return false; }
    if (qty <= 0) { error = "Transfer quantity must be greater than zero."; return false; }

    if (node->data.locationStocks.empty()) {
        node->data.locationStocks.push_back({node->data.location, node->data.quantity});
    }

    LocationStock* src = nullptr;
    LocationStock* dst = nullptr;
    for (auto& ls : node->data.locationStocks) {
        if (toLowerCopy(ls.location) == toLowerCopy(fromLoc)) src = &ls;
        if (toLowerCopy(ls.location) == toLowerCopy(toLoc)) dst = &ls;
    }
    if (!src || src->quantity < qty) {
        error = "Insufficient stock at '" + fromLoc + "' (available: " + std::to_string(src ? src->quantity : 0) + ").";
        return false;
    }

    src->quantity -= qty;
    if (!dst) node->data.locationStocks.push_back({toLoc, qty});
    else dst->quantity += qty;

    // Keep primary display location at whichever holds most stock
    auto best = std::max_element(node->data.locationStocks.begin(), node->data.locationStocks.end(),
                                 [](const LocationStock& a, const LocationStock& b) { return a.quantity < b.quantity; });
    if (best != node->data.locationStocks.end()) node->data.location = best->location;
    syncLocationStockTotal(node->data);

    addTransactionInternal(code, node->data.itemName, StockMoveType::Transfer, 0, node->data.quantity,
                           node->data.price, fromLoc + " -> " + toLoc + " (" + std::to_string(qty) + " " + node->data.unit + ")" + (note.empty() ? "" : (" | " + note)));
    recordAudit("TRANSFER", "#" + std::to_string(code) + " " + fromLoc + "->" + toLoc);
    return true;
}

bool Inventory::returnToSupplier(int code, int qty, const std::string& reason, std::string& error) {
    return recordStockMovement(code, StockMoveType::SupplierReturn, qty,
                               reason.empty() ? "Returned to supplier" : ("Return to supplier: " + reason), "", error);
}

std::vector<StockCountDiscrepancy> Inventory::computeDiscrepancies(const std::vector<std::pair<int, int>>& counted) const {
    std::vector<StockCountDiscrepancy> out;
    for (const auto& [code, countedQty] : counted) {
        const InventoryItem* it = findByCode(code);
        if (!it) continue;
        const int variance = countedQty - it->quantity;
        if (variance == 0) continue;
        const double uc = it->costPrice > 0.0 ? it->costPrice : it->price;
        out.push_back({it->itemCode, it->sku, it->itemName, it->quantity, countedQty, variance,
                       MoneyCents::fromDouble(variance * uc)});
    }
    return out;
}

bool Inventory::applyStockCount(const std::vector<std::pair<int, int>>& counted, const std::string& note, std::string& error) {
    error.clear();
    for (const auto& [code, countedQty] : counted) {
        if (countedQty < 0) { error = "Counted quantity cannot be negative."; return false; }
        const InventoryItem* it = findByCode(code);
        if (!it) continue;
        const int diff = countedQty - it->quantity;
        if (diff == 0) continue;
        if (!recordStockMovement(code, StockMoveType::StockCount, diff,
                                 note.empty() ? "Physical stock count" : note, "", error)) return false;
    }
    return true;
}

bool Inventory::voidTransaction(int txId, std::string& error) {
    error.clear();
    for (auto& t : transactions) {
        if (t.id != txId) continue;
        if (t.isVoided) { error = "Transaction already voided."; return false; }
        Node* n = findNodeByCode(t.itemCode);
        if (n && t.quantityChange != 0) {
            const long long next = static_cast<long long>(n->data.quantity) - t.quantityChange;
            if (next < 0) { error = "Cannot void: would result in negative stock."; return false; }
            n->data.quantity = static_cast<int>(next);
            if (!n->data.locationStocks.empty()) n->data.locationStocks[0].quantity = std::max(0, n->data.locationStocks[0].quantity - t.quantityChange);
        }
        t.isVoided = true;
        recordAudit("VOID_TX", "TX #" + std::to_string(txId));
        return true;
    }
    error = "Transaction not found.";
    return false;
}

bool Inventory::restoreTransaction(int txId, std::string& error) {
    error.clear();
    for (auto& t : transactions) {
        if (t.id != txId) continue;
        if (!t.isVoided) { error = "Transaction is not voided."; return false; }
        Node* n = findNodeByCode(t.itemCode);
        if (n && t.quantityChange != 0) {
            const long long next = static_cast<long long>(n->data.quantity) + t.quantityChange;
            if (next < 0) { error = "Cannot restore: insufficient stock."; return false; }
            n->data.quantity = static_cast<int>(next);
            if (!n->data.locationStocks.empty()) n->data.locationStocks[0].quantity = std::max(0, n->data.locationStocks[0].quantity + t.quantityChange);
        }
        t.isVoided = false;
        recordAudit("RESTORE_TX", "TX #" + std::to_string(txId));
        return true;
    }
    error = "Transaction not found.";
    return false;
}

const std::vector<StockTransaction>& Inventory::getTransactions() const { return transactions; }
void Inventory::clearTransactions() { transactions.clear(); }

// --- SEARCH & INDEXED LOOKUPS ---
const InventoryItem* Inventory::findByCode(int code) const {
    const Node* n = findNodeByCode(code);
    return n ? &n->data : nullptr;
}

const InventoryItem* Inventory::findByBarcodeOrSku(const std::string& code) const {
    const std::string key = toLowerCopy(trimCopy(code));
    if (key.empty()) return nullptr;
    auto itB = barcodeIndex.find(key);
    if (itB != barcodeIndex.end()) return &itB->second->data;
    auto itS = skuIndex.find(key);
    if (itS != skuIndex.end()) return &itS->second->data;
    int num = 0;
    if (parseIntSafe(key, num)) return findByCode(num);
    return nullptr;
}

std::vector<InventoryItem> Inventory::searchByName(const std::string& query, bool exactMatch) const {
    std::vector<InventoryItem> res;
    const std::string needle = trimCopy(query);
    if (needle.empty()) return res;
    const std::string ln = toLowerCopy(needle);
    for (const Node* c = head; c; c = c->next) {
        if (exactMatch ? (c->data.itemName == needle) : (toLowerCopy(c->data.itemName).find(ln) != std::string::npos))
            res.push_back(c->data);
    }
    return res;
}

std::vector<InventoryItem> Inventory::search(const std::string& query) const {
    const std::string needle = toLowerCopy(trimCopy(query));
    if (needle.empty()) return getAllItems();
    std::vector<InventoryItem> res;
    for (const Node* c = head; c; c = c->next) {
        const auto& it = c->data;
        if (std::to_string(it.itemCode).find(needle) != std::string::npos ||
            toLowerCopy(it.sku).find(needle) != std::string::npos ||
            toLowerCopy(it.itemName).find(needle) != std::string::npos ||
            toLowerCopy(it.category).find(needle) != std::string::npos ||
            toLowerCopy(it.barcode).find(needle) != std::string::npos ||
            toLowerCopy(it.batchNumber).find(needle) != std::string::npos ||
            toLowerCopy(getSupplierName(it.supplierId)).find(needle) != std::string::npos) {
            res.push_back(it);
        }
    }
    return res;
}

std::vector<InventoryItem> Inventory::getAllItems() const {
    std::vector<InventoryItem> out;
    for (const Node* c = head; c; c = c->next) out.push_back(c->data);
    return out;
}

std::vector<InventoryItem> Inventory::getSortedItems(SortField field, bool ascending) const {
    auto items = getAllItems();
    if (field == SortField::None) {
        if (!ascending) std::reverse(items.begin(), items.end());
        return items;
    }
    std::sort(items.begin(), items.end(), [field, ascending](const InventoryItem& a, const InventoryItem& b) {
        int cmp = 0;
        switch (field) {
            case SortField::Code:       cmp = (a.itemCode < b.itemCode) ? -1 : (a.itemCode > b.itemCode ? 1 : 0); break;
            case SortField::Name:       { auto x=toLowerCopy(a.itemName), y=toLowerCopy(b.itemName); cmp = x<y?-1:(x>y?1:0); break; }
            case SortField::Category:   { auto x=toLowerCopy(a.category), y=toLowerCopy(b.category); cmp = x<y?-1:(x>y?1:0); break; }
            case SortField::Quantity:   cmp = (a.quantity < b.quantity) ? -1 : (a.quantity > b.quantity ? 1 : 0); break;
            case SortField::Price:      cmp = (a.price < b.price) ? -1 : (a.price > b.price ? 1 : 0); break;
            case SortField::TotalValue: { double x=a.price*a.quantity, y=b.price*b.quantity; cmp = x<y?-1:(x>y?1:0); break; }
            case SortField::None:       break;
        }
        if (cmp == 0) return a.itemCode < b.itemCode;
        return ascending ? (cmp < 0) : (cmp > 0);
    });
    return items;
}

std::vector<std::string> Inventory::getCategories() const {
    std::set<std::string> s;
    for (const Node* c = head; c; c = c->next) if (!c->data.category.empty()) s.insert(c->data.category);
    return std::vector<std::string>(s.begin(), s.end());
}

std::vector<std::string> Inventory::getAllLocations() const {
    std::set<std::string> s = {"Main Store", "Warehouse A", "Warehouse B"};
    for (const Node* c = head; c; c = c->next) {
        if (!c->data.location.empty()) s.insert(c->data.location);
        for (const auto& ls : c->data.locationStocks) if (!ls.location.empty()) s.insert(ls.location);
    }
    return std::vector<std::string>(s.begin(), s.end());
}

std::vector<InventoryItem> Inventory::getProductsBySupplier(int supplierId) const {
    std::vector<InventoryItem> out;
    for (const Node* c = head; c; c = c->next) if (c->data.supplierId == supplierId) out.push_back(c->data);
    return out;
}

int Inventory::daysUntilExpiry(const std::string& isoDate) {
    const std::string t = trimCopy(isoDate);
    if (t.size() != 10 || t[4] != '-' || t[7] != '-') return 99999;
    int y=0, m=0, d=0;
    if (!parseIntSafe(t.substr(0,4),y) || !parseIntSafe(t.substr(5,2),m) || !parseIntSafe(t.substr(8,2),d)) return 99999;
    std::tm tm{}; tm.tm_year=y-1900; tm.tm_mon=m-1; tm.tm_mday=d; tm.tm_hour=12;
    const std::time_t tt = std::mktime(&tm);
    if (tt == static_cast<std::time_t>(-1)) return 99999;
    return static_cast<int>(std::difftime(tt, std::time(nullptr)) / 86400.0);
}

std::vector<InventoryItem> Inventory::getExpiringItems(int daysAhead) const {
    std::vector<InventoryItem> out;
    for (const Node* c = head; c; c = c->next) {
        if (daysUntilExpiry(c->data.expiryDate) <= daysAhead) out.push_back(c->data);
    }
    std::sort(out.begin(), out.end(), [](const InventoryItem& a, const InventoryItem& b) {
        return daysUntilExpiry(a.expiryDate) < daysUntilExpiry(b.expiryDate);
    });
    return out;
}

std::vector<InventoryItem> Inventory::getLowStockItems() const {
    std::vector<InventoryItem> out;
    for (const Node* c = head; c; c = c->next) {
        if (c->data.quantity <= c->data.minStockLevel) out.push_back(c->data);
    }
    std::sort(out.begin(), out.end(), [](const InventoryItem& a, const InventoryItem& b) { return a.quantity < b.quantity; });
    return out;
}

// --- VALUATION ---
std::size_t Inventory::getItemCount() const { std::size_t n=0; for (const Node* c=head; c; c=c->next) n++; return n; }
int Inventory::getTotalUnits() const { int t=0; for (const Node* c=head; c; c=c->next) t+=c->data.quantity; return t; }
double Inventory::getTotalValue() const { double t=0; for (const Node* c=head; c; c=c->next) t+=c->data.price*c->data.quantity; return t; }
double Inventory::getTotalCostValue() const {
    double t = 0;
    for (const Node* c = head; c; c = c->next) t += (c->data.costPrice > 0.0 ? c->data.costPrice : c->data.price) * c->data.quantity;
    return t;
}
double Inventory::getPotentialProfit() const { return getTotalValue() - getTotalCostValue(); }
bool Inventory::isItemLowStock(const InventoryItem& item) const {
    const int th = item.minStockLevel >= 0 ? item.minStockLevel : settings.defaultMinStock;
    return item.quantity > 0 && item.quantity <= th;
}
std::size_t Inventory::getLowStockCount(int thresholdOverride) const {
    std::size_t n = 0;
    for (const Node* c = head; c; c = c->next) {
        const int th = thresholdOverride >= 0 ? thresholdOverride : c->data.minStockLevel;
        if (c->data.quantity > 0 && c->data.quantity <= th) n++;
    }
    return n;
}
std::size_t Inventory::getOutOfStockCount() const {
    std::size_t n = 0;
    for (const Node* c = head; c; c = c->next) if (c->data.quantity == 0) n++;
    return n;
}

// --- POINT OF SALE (POS) ---
bool Inventory::completeSale(const std::vector<SaleItem>& cartItems, int customerId,
                             PaymentMethod method, MoneyCents::Cents discountCents,
                             bool applyTax, MoneyCents::Cents tenderedCents,
                             const std::string& note, Sale& outSale, std::string& error) {
    error.clear();
    if (cartItems.empty()) { error = "Cart is empty."; return false; }

    // Validate all quantities & stock availability before mutating anything (atomic!)
    std::map<int, int> requestedByCode;
    for (const auto& li : cartItems) {
        if (li.quantity <= 0) { error = "Cart item quantity must be greater than zero."; return false; }
        requestedByCode[li.itemCode] += li.quantity;
    }
    for (const auto& [code, reqQty] : requestedByCode) {
        const InventoryItem* prod = findByCode(code);
        if (!prod) { error = "Product #" + std::to_string(code) + " not found."; return false; }
        if (prod->quantity < reqQty) {
            error = "Insufficient stock for '" + prod->itemName + "' (available: " + std::to_string(prod->quantity) + ").";
            return false;
        }
    }

    if (method == PaymentMethod::Credit && (customerId <= 0 || findCustomerById(customerId) == nullptr)) {
        error = "Select a customer for Credit sales.";
        return false;
    }

    MoneyCents::Cents subtotal = 0;
    MoneyCents::Cents cogs = 0;
    bool est = false;
    std::vector<SaleItem> finalized;
    for (const auto& raw : cartItems) {
        const InventoryItem* prod = findByCode(raw.itemCode);
        SaleItem s = raw;
        s.itemName = prod->itemName;
        s.unit = prod->unit;
        s.unitPriceCents = raw.unitPriceCents > 0 ? raw.unitPriceCents : MoneyCents::fromDouble(prod->price);
        if (prod->costPrice > 0.0) {
            s.unitCostCents = MoneyCents::fromDouble(prod->costPrice);
            s.hasCost = true;
        } else {
            s.unitCostCents = 0;
            s.hasCost = false;
            est = true;
        }
        subtotal += s.unitPriceCents * s.quantity;
        cogs += s.unitCostCents * s.quantity;
        finalized.push_back(s);
    }

    const MoneyCents::Cents safeDiscount = std::clamp<MoneyCents::Cents>(discountCents, 0, subtotal);
    const MoneyCents::Cents afterDiscount = subtotal - safeDiscount;
    const MoneyCents::Cents tax = applyTax ? MoneyCents::percentOf(afterDiscount, settings.taxRatePct) : 0;
    const MoneyCents::Cents total = afterDiscount + tax;

    MoneyCents::Cents tendered = tenderedCents;
    MoneyCents::Cents change = 0;
    if (method == PaymentMethod::Credit) {
        tendered = 0;
        change = 0;
    } else if (method == PaymentMethod::Cash) {
        if (tendered < total) { error = "Cash tendered is less than total amount."; return false; }
        change = tendered - total;
    } else {
        tendered = total;
        change = 0;
    }

    // Build Sale record with invoice number
    Sale sale;
    sale.id = nextSaleId++;
    const std::string yr = currentDateIso().substr(0, 4);
    char invBuf[32]{};
    std::snprintf(invBuf, sizeof(invBuf), "INV-%s-%04d", yr.c_str(), sale.id);
    sale.invoiceNumber = invBuf;
    sale.timestamp = currentTimestamp();
    sale.dayKey = currentDateIso();
    sale.customerId = customerId;
    sale.customerName = customerId > 0 ? findCustomerById(customerId)->name : "Walk-in Customer";
    sale.items = finalized;
    sale.subtotalCents = subtotal;
    sale.discountCents = safeDiscount;
    sale.taxCents = tax;
    sale.totalCents = total;
    sale.tenderedCents = tendered;
    sale.changeCents = change;
    sale.cogsCents = cogs;
    sale.profitIsEstimate = est;
    sale.paymentMethod = method;
    sale.isRefunded = false;
    sale.cashier = activeActorName();
    sale.note = trimCopy(note);

    // Deduct stock atomically
    for (const auto& li : sale.items) {
        std::string mErr;
        recordStockMovement(li.itemCode, StockMoveType::Sale, li.quantity,
                            sale.invoiceNumber + " (" + paymentMethodLabel(method) + ")", "", mErr);
    }

    // Record customer receivable if credit sale
    if (method == PaymentMethod::Credit && customerId > 0) {
        std::string cErr;
        recordCustomerCredit(customerId, total, "", sale.invoiceNumber, cErr);
    }

    sales.insert(sales.begin(), sale);
    outSale = sale;
    recordAudit("POS_SALE", sale.invoiceNumber + " " + MoneyCents::formatWithCurrency(settings.currency, total));
    return true;
}

bool Inventory::refundSale(int saleId, const std::string& reason, std::string& error) {
    error.clear();
    for (auto& s : sales) {
        if (s.id != saleId) continue;
        if (s.isRefunded) { error = "Sale has already been refunded/cancelled."; return false; }

        for (const auto& li : s.items) {
            std::string mErr;
            recordStockMovement(li.itemCode, StockMoveType::Refund, li.quantity,
                                "Refund " + s.invoiceNumber + (reason.empty() ? "" : (" | " + reason)), "", mErr);
        }

        if (s.paymentMethod == PaymentMethod::Credit && s.customerId > 0) {
            CreditLedgerEntry ce;
            ce.id = nextCreditId++;
            ce.customerId = s.customerId;
            ce.timestamp = currentTimestamp();
            ce.type = CreditEntryType::RefundCredit;
            ce.amountCents = s.totalCents;
            ce.paymentMethod = "Refund";
            ce.reference = "Refund " + s.invoiceNumber;
            ce.actor = activeActorName();
            creditLedger.insert(creditLedger.begin(), ce);
            recomputeCustomerDebt(s.customerId);
            if (!creditLedger.empty()) {
                creditLedger[0].balanceAfterCents = findCustomerById(s.customerId)->debtCents;
            }
        }

        s.isRefunded = true;
        recordAudit("REFUND_SALE", s.invoiceNumber + (reason.empty() ? "" : (" | " + reason)));
        return true;
    }
    error = "Sale not found.";
    return false;
}

const std::vector<Sale>& Inventory::getSales() const { return sales; }
const Sale* Inventory::findSaleById(int id) const {
    for (const auto& s : sales) if (s.id == id) return &s;
    return nullptr;
}
std::vector<Sale> Inventory::getSalesForCustomer(int customerId) const {
    std::vector<Sale> out;
    for (const auto& s : sales) if (s.customerId == customerId) out.push_back(s);
    return out;
}

// --- CUSTOMERS & CREDIT LEDGER ---
const std::vector<Customer>& Inventory::getCustomers() const { return customers; }
const Customer* Inventory::findCustomerById(int id) const {
    for (const auto& c : customers) if (c.id == id) return &c;
    return nullptr;
}

const Customer* Inventory::findDuplicateCustomer(const std::string& name, const std::string& phone, int excludeId) const {
    const std::string nk = SecurityUtil::normalizeNameKey(name);
    const std::string pk = SecurityUtil::normalizeEthiopianPhone(phone);
    for (const auto& c : customers) {
        if (c.isArchived || c.id == excludeId) continue;
        if (!pk.empty() && SecurityUtil::normalizeEthiopianPhone(c.phone) == pk) return &c;
        if (!nk.empty() && SecurityUtil::normalizeNameKey(c.name) == nk) return &c;
    }
    return nullptr;
}

bool Inventory::addCustomer(Customer c, int& outId, std::string& error) {
    error.clear();
    c.name = trimCopy(c.name);
    if (c.name.empty()) { error = "Customer name is required."; return false; }
    c.id = nextCustomerId++;
    c.phone = trimCopy(c.phone);
    c.address = trimCopy(c.address);
    c.notes = trimCopy(c.notes);
    c.promiseDate = trimCopy(c.promiseDate);
    c.debtCents = 0;
    c.isArchived = false;
    outId = c.id;
    customers.push_back(c);
    recordAudit("ADD_CUSTOMER", c.name);
    return true;
}

bool Inventory::updateCustomer(const Customer& c, std::string& error) {
    error.clear();
    if (trimCopy(c.name).empty()) { error = "Customer name is required."; return false; }
    for (auto& ex : customers) {
        if (ex.id == c.id) {
            ex.name = trimCopy(c.name);
            ex.phone = trimCopy(c.phone);
            ex.address = trimCopy(c.address);
            ex.notes = trimCopy(c.notes);
            ex.promiseDate = trimCopy(c.promiseDate);
            recordAudit("EDIT_CUSTOMER", ex.name);
            return true;
        }
    }
    error = "Customer not found.";
    return false;
}

bool Inventory::setCustomerArchived(int customerId, bool archived, std::string& error) {
    error.clear();
    for (auto& c : customers) {
        if (c.id != customerId) continue;
        if (archived && c.debtCents > 0) {
            error = "Cannot archive customer with unpaid debt (" + MoneyCents::formatWithCurrency(settings.currency, c.debtCents) + ").";
            return false;
        }
        c.isArchived = archived;
        recordAudit(archived ? "ARCHIVE_CUSTOMER" : "UNARCHIVE_CUSTOMER", c.name);
        return true;
    }
    error = "Customer not found.";
    return false;
}

void Inventory::recomputeCustomerDebt(int customerId) {
    MoneyCents::Cents bal = 0;
    for (auto it = creditLedger.rbegin(); it != creditLedger.rend(); ++it) {
        if (it->customerId != customerId || it->isVoided) continue;
        if (it->type == CreditEntryType::CreditSale) bal += it->amountCents;
        else bal -= it->amountCents;
        if (bal < 0) bal = 0;
        it->balanceAfterCents = bal;
    }
    for (auto& c : customers) {
        if (c.id == customerId) { c.debtCents = bal; break; }
    }
}

bool Inventory::recordCustomerCredit(int customerId, MoneyCents::Cents amountCents,
                                     const std::string& promiseDate, const std::string& ref, std::string& error) {
    error.clear();
    if (amountCents <= 0) { error = "Credit amount must be greater than zero."; return false; }
    Customer* cust = nullptr;
    for (auto& c : customers) if (c.id == customerId) { cust = &c; break; }
    if (!cust) { error = "Customer not found."; return false; }

    CreditLedgerEntry e;
    e.id = nextCreditId++;
    e.customerId = customerId;
    e.timestamp = currentTimestamp();
    e.type = CreditEntryType::CreditSale;
    e.amountCents = amountCents;
    e.paymentMethod = "Credit";
    e.reference = trimCopy(ref);
    e.actor = activeActorName();
    creditLedger.insert(creditLedger.begin(), e);

    if (!trimCopy(promiseDate).empty()) cust->promiseDate = trimCopy(promiseDate);
    recomputeCustomerDebt(customerId);
    recordAudit("CREDIT_SALE", cust->name + " " + MoneyCents::formatWithCurrency(settings.currency, amountCents));
    return true;
}

bool Inventory::recordCustomerRepayment(int customerId, MoneyCents::Cents paidCents,
                                        const std::string& method, const std::string& ref,
                                        MoneyCents::PaymentSplit& outSplit, std::string& error) {
    error.clear();
    if (paidCents <= 0) { error = "Payment amount must be greater than zero."; return false; }
    Customer* cust = nullptr;
    for (auto& c : customers) if (c.id == customerId) { cust = &c; break; }
    if (!cust) { error = "Customer not found."; return false; }
    if (cust->debtCents <= 0) { error = "Customer has no outstanding balance."; return false; }

    outSplit = MoneyCents::calculatePaymentSplit(paidCents, cust->debtCents);
    const bool wasOverdue = isCustomerOverdue(*cust);

    CreditLedgerEntry e;
    e.id = nextCreditId++;
    e.customerId = customerId;
    e.timestamp = currentTimestamp();
    e.type = CreditEntryType::Repayment;
    e.amountCents = outSplit.appliedCents;
    e.paymentMethod = method.empty() ? "Cash" : method;
    e.reference = trimCopy(ref);
    e.actor = activeActorName();
    creditLedger.insert(creditLedger.begin(), e);

    if (wasOverdue) cust->lateCount++;
    else cust->onTimeCount++;
    recomputeCustomerDebt(customerId);
    if (cust->debtCents == 0) cust->promiseDate.clear();
    recordAudit("REPAYMENT", cust->name + " " + MoneyCents::formatWithCurrency(settings.currency, outSplit.appliedCents));
    return true;
}

bool Inventory::voidCreditEntry(int entryId, bool voided, std::string& error) {
    error.clear();
    for (auto& e : creditLedger) {
        if (e.id != entryId) continue;
        e.isVoided = voided;
        recomputeCustomerDebt(e.customerId);
        recordAudit(voided ? "VOID_CREDIT" : "RESTORE_CREDIT", "Entry #" + std::to_string(entryId));
        return true;
    }
    error = "Credit entry not found.";
    return false;
}

std::vector<CreditLedgerEntry> Inventory::getCreditHistoryForCustomer(int customerId) const {
    std::vector<CreditLedgerEntry> out;
    for (const auto& e : creditLedger) if (e.customerId == customerId) out.push_back(e);
    return out;
}

MoneyCents::Cents Inventory::getTotalReceivablesCents() const {
    MoneyCents::Cents t = 0;
    for (const auto& c : customers) if (!c.isArchived) t += c.debtCents;
    return t;
}

bool Inventory::isCustomerOverdue(const Customer& c) {
    if (c.debtCents <= 0 || c.promiseDate.empty()) return false;
    return daysUntilExpiry(c.promiseDate) < 0;
}

int Inventory::getOverdueCustomerCount() const {
    int n = 0;
    for (const auto& c : customers) if (!c.isArchived && isCustomerOverdue(c)) n++;
    return n;
}

CustomerTrust Inventory::evaluateCustomerTrust(const Customer& c) {
    if (c.lateCount >= 2 || (isCustomerOverdue(c) && c.lateCount >= 1)) return CustomerTrust::LateRisk;
    if (c.onTimeCount + c.lateCount == 0) return CustomerTrust::New;
    if ((c.onTimeCount * 100) / (c.onTimeCount + c.lateCount) >= 75) return CustomerTrust::Reliable;
    return CustomerTrust::Mixed;
}

// --- SUPPLIERS ---
const std::vector<Supplier>& Inventory::getSuppliers() const { return suppliers; }
const Supplier* Inventory::findSupplierById(int id) const {
    for (const auto& s : suppliers) if (s.id == id) return &s;
    return nullptr;
}
std::string Inventory::getSupplierName(int id) const {
    const Supplier* s = findSupplierById(id);
    return s ? s->name : "";
}
bool Inventory::addSupplier(Supplier sup, int& outId, std::string& error) {
    error.clear();
    sup.name = trimCopy(sup.name);
    if (sup.name.empty()) { error = "Supplier name is required."; return false; }
    sup.id = nextSupplierId++;
    sup.contactPerson = trimCopy(sup.contactPerson);
    sup.phone = trimCopy(sup.phone);
    sup.email = trimCopy(sup.email);
    sup.address = trimCopy(sup.address);
    sup.hub = trimCopy(sup.hub);
    outId = sup.id;
    suppliers.push_back(sup);
    recordAudit("ADD_SUPPLIER", sup.name);
    return true;
}
bool Inventory::updateSupplier(const Supplier& sup, std::string& error) {
    error.clear();
    if (trimCopy(sup.name).empty()) { error = "Supplier name is required."; return false; }
    for (auto& s : suppliers) {
        if (s.id == sup.id) {
            s.name = trimCopy(sup.name); s.contactPerson = trimCopy(sup.contactPerson);
            s.phone = trimCopy(sup.phone); s.email = trimCopy(sup.email);
            s.address = trimCopy(sup.address); s.hub = trimCopy(sup.hub);
            return true;
        }
    }
    error = "Supplier not found.";
    return false;
}
bool Inventory::deleteSupplier(int id, std::string& error) {
    error.clear();
    auto it = std::find_if(suppliers.begin(), suppliers.end(), [id](const Supplier& s) { return s.id == id; });
    if (it == suppliers.end()) { error = "Supplier not found."; return false; }
    suppliers.erase(it);
    for (Node* c = head; c; c = c->next) if (c->data.supplierId == id) c->data.supplierId = 0;
    return true;
}
std::size_t Inventory::getOpenPoCountForSupplier(int supplierId) const {
    std::size_t n = 0;
    for (const auto& po : purchaseOrders)
        if (po.supplierId == supplierId && (po.status == POStatus::Pending || po.status == POStatus::Partial)) n++;
    return n;
}
std::size_t Inventory::getProductCountForSupplier(int supplierId) const {
    std::size_t n = 0;
    for (const Node* c = head; c; c = c->next) if (c->data.supplierId == supplierId) n++;
    return n;
}

// --- PURCHASE ORDERS ---
const std::vector<PurchaseOrder>& Inventory::getPurchaseOrders() const { return purchaseOrders; }
const PurchaseOrder* Inventory::findPurchaseOrderById(int id) const {
    for (const auto& po : purchaseOrders) if (po.id == id) return &po;
    return nullptr;
}
bool Inventory::createPurchaseOrder(int supplierId, const std::vector<PurchaseOrderItem>& items,
                                    const std::string& note, int& outId, std::string& error) {
    error.clear();
    if (items.empty()) { error = "Add at least one product to the PO."; return false; }
    PurchaseOrder po;
    po.id = nextPoId++;
    char buf[32]{}; std::snprintf(buf, sizeof(buf), "PO-%04d", po.id);
    po.orderNumber = buf;
    po.supplierId = supplierId;
    po.orderDate = currentDateIso();
    po.status = POStatus::Pending;
    po.note = trimCopy(note);
    for (const auto& li : items) {
        if (li.orderedQty <= 0) { error = "Order quantity must be > 0."; return false; }
        PurchaseOrderItem cl = li; cl.receivedQty = 0;
        if (const InventoryItem* ex = findByCode(li.itemCode); ex && cl.itemName.empty()) cl.itemName = ex->itemName;
        po.items.push_back(cl);
    }
    outId = po.id;
    purchaseOrders.insert(purchaseOrders.begin(), po);
    recordAudit("CREATE_PO", po.orderNumber);
    return true;
}

int Inventory::autoCreateReorderPOs(std::string& error) {
    error.clear();
    std::map<int, std::vector<PurchaseOrderItem>> bySup;
    for (const auto& it : getLowStockItems()) {
        const int target = std::max(settings.defaultReorderTarget, it.minStockLevel * 2);
        const int need = std::max(0, target - it.quantity);
        if (need <= 0) continue;
        bySup[it.supplierId].push_back({it.itemCode, it.itemName, need, 0, it.costPrice > 0.0 ? it.costPrice : it.price});
    }
    int created = 0;
    for (const auto& [supId, lines] : bySup) {
        int poId = 0;
        if (createPurchaseOrder(supId, lines, "Auto-reorder recommendation", poId, error)) created++;
    }
    return created;
}

bool Inventory::receivePurchaseOrderItem(int poId, int itemCode, int receiveQty, const std::string& note, std::string& error) {
    error.clear();
    if (receiveQty <= 0) { error = "Receive quantity must be > 0."; return false; }
    for (auto& po : purchaseOrders) {
        if (po.id != poId) continue;
        if (po.status == POStatus::Cancelled || po.status == POStatus::Received) { error = "PO is closed."; return false; }
        bool found = false;
        for (auto& li : po.items) {
            if (li.itemCode != itemCode) continue;
            found = true;
            const int rem = li.orderedQty - li.receivedQty;
            if (receiveQty > rem) { error = "Cannot receive more than remaining (" + std::to_string(rem) + ")."; return false; }
            if (!recordStockMovement(itemCode, StockMoveType::PurchaseReceive, receiveQty,
                                     po.orderNumber + (note.empty() ? "" : (" | " + note)), "", error)) return false;
            li.receivedQty += receiveQty;
            break;
        }
        if (!found) { error = "Item not in PO."; return false; }
        bool all = true, any = false;
        for (const auto& li : po.items) {
            if (li.receivedQty < li.orderedQty) all = false;
            if (li.receivedQty > 0) any = true;
        }
        po.status = all ? POStatus::Received : (any ? POStatus::Partial : POStatus::Pending);
        return true;
    }
    error = "PO not found.";
    return false;
}

bool Inventory::receiveAllPendingPurchaseOrder(int poId, std::string& error) {
    error.clear();
    for (auto& po : purchaseOrders) {
        if (po.id != poId) continue;
        if (po.status == POStatus::Cancelled || po.status == POStatus::Received) { error = "PO is closed."; return false; }
        for (auto& li : po.items) {
            const int rem = li.orderedQty - li.receivedQty;
            if (rem > 0) {
                if (!recordStockMovement(li.itemCode, StockMoveType::PurchaseReceive, rem, po.orderNumber + " (full)", "", error)) return false;
                li.receivedQty = li.orderedQty;
            }
        }
        po.status = POStatus::Received;
        recordAudit("RECEIVE_PO", po.orderNumber);
        return true;
    }
    error = "PO not found.";
    return false;
}

bool Inventory::cancelPurchaseOrder(int poId, std::string& error) {
    error.clear();
    for (auto& po : purchaseOrders) {
        if (po.id == poId) {
            if (po.status == POStatus::Received) { error = "Cannot cancel received PO."; return false; }
            po.status = POStatus::Cancelled;
            recordAudit("CANCEL_PO", po.orderNumber);
            return true;
        }
    }
    error = "PO not found.";
    return false;
}

std::string Inventory::formatPoOrderSms(const PurchaseOrder& po, const std::string& businessName, const std::string& supplierName) {
    std::ostringstream oss;
    oss << "Purchase Order " << po.orderNumber << " from " << businessName << "\n";
    if (!supplierName.empty()) oss << "To: " << supplierName << "\n";
    oss << "Date: " << po.orderDate << "\n---\n";
    for (const auto& li : po.items) {
        oss << "- " << li.itemName << ": " << (li.orderedQty - li.receivedQty) << " units\n";
    }
    if (!po.note.empty()) oss << "Note: " << po.note << "\n";
    return oss.str();
}

// --- FINANCE, EXPENSES & CASH REGISTER ---
bool Inventory::addExpense(ExpenseCategory cat, MoneyCents::Cents amountCents,
                           const std::string& method, const std::string& note, std::string& error) {
    error.clear();
    if (amountCents <= 0) { error = "Expense amount must be greater than zero."; return false; }
    Expense e;
    e.id = nextExpenseId++;
    e.timestamp = currentTimestamp();
    e.dayKey = currentDateIso();
    e.category = cat;
    e.amountCents = amountCents;
    e.paymentMethod = method.empty() ? "Cash" : method;
    e.note = trimCopy(note);
    e.actor = activeActorName();
    expenses.insert(expenses.begin(), e);
    recordAudit("ADD_EXPENSE", expenseCategoryLabel(cat) + " " + MoneyCents::formatWithCurrency(settings.currency, amountCents));
    return true;
}

bool Inventory::voidExpense(int expenseId, bool voided, std::string& error) {
    error.clear();
    for (auto& e : expenses) {
        if (e.id == expenseId) { e.isVoided = voided; return true; }
    }
    error = "Expense not found.";
    return false;
}

const std::vector<Expense>& Inventory::getExpenses() const { return expenses; }

const CashRegisterSession* Inventory::getOpenRegister() const {
    for (const auto& r : registerSessions) if (r.isOpen) return &r;
    return nullptr;
}

bool Inventory::openCashRegister(MoneyCents::Cents openingCents, const std::string& note, std::string& error) {
    error.clear();
    if (getOpenRegister() != nullptr) { error = "A cash register shift is already open."; return false; }
    if (openingCents < 0) { error = "Opening balance cannot be negative."; return false; }
    CashRegisterSession s;
    s.id = nextRegisterId++;
    s.dayKey = currentDateIso();
    s.openedAt = currentTimestamp();
    s.isOpen = true;
    s.openingBalanceCents = openingCents;
    s.openedBy = activeActorName();
    s.note = trimCopy(note);
    registerSessions.insert(registerSessions.begin(), s);
    recordAudit("OPEN_REGISTER", MoneyCents::formatWithCurrency(settings.currency, openingCents));
    return true;
}

bool Inventory::recordRegisterCashMove(bool isCashIn, MoneyCents::Cents amountCents, const std::string& note, std::string& error) {
    error.clear();
    if (amountCents <= 0) { error = "Amount must be greater than zero."; return false; }
    for (auto& r : registerSessions) {
        if (!r.isOpen) continue;
        if (isCashIn) r.manualCashInCents += amountCents;
        else r.manualCashOutCents += amountCents;
        recordAudit(isCashIn ? "CASH_IN" : "CASH_OUT", MoneyCents::formatWithCurrency(settings.currency, amountCents) + " " + note);
        return true;
    }
    error = "Open a cash register shift first.";
    return false;
}

MoneyCents::Cents Inventory::getExpectedRegisterCashCents() const {
    const CashRegisterSession* reg = getOpenRegister();
    if (!reg) return 0;
    MoneyCents::Cents expected = reg->openingBalanceCents + reg->manualCashInCents - reg->manualCashOutCents;
    for (const auto& s : sales) {
        if (!s.isRefunded && s.dayKey == reg->dayKey && s.paymentMethod == PaymentMethod::Cash) {
            expected += s.totalCents;
        }
    }
    for (const auto& ce : creditLedger) {
        if (!ce.isVoided && ce.type == CreditEntryType::Repayment &&
            ce.timestamp.rfind(reg->dayKey, 0) == 0 && toLowerCopy(ce.paymentMethod) == "cash") {
            expected += ce.amountCents;
        }
    }
    for (const auto& ex : expenses) {
        if (!ex.isVoided && ex.dayKey == reg->dayKey && toLowerCopy(ex.paymentMethod) == "cash") {
            expected -= ex.amountCents;
        }
    }
    return expected;
}

bool Inventory::closeCashRegister(MoneyCents::Cents countedCents, const std::string& note,
                                  MoneyCents::Cents& outExpected, MoneyCents::Cents& outVariance, std::string& error) {
    error.clear();
    outExpected = getExpectedRegisterCashCents();
    for (auto& r : registerSessions) {
        if (!r.isOpen) continue;
        r.countedClosingCents = countedCents;
        r.closedAt = currentTimestamp();
        r.closedBy = activeActorName();
        if (!trimCopy(note).empty()) r.note = trimCopy(note);
        r.isOpen = false;
        outVariance = countedCents - outExpected;
        recordAudit("CLOSE_REGISTER", "Expected " + MoneyCents::formatWithCurrency(settings.currency, outExpected) +
                                      " Counted " + MoneyCents::formatWithCurrency(settings.currency, countedCents));
        return true;
    }
    error = "No open cash register session.";
    return false;
}

const std::vector<CashRegisterSession>& Inventory::getRegisterHistory() const { return registerSessions; }

FinancialSummary Inventory::getFinancialSummary(int lookbackDays) const {
    FinancialSummary fs;
    const std::string cutoff = dateDaysAgoIso(std::max(0, lookbackDays - 1));
    for (const auto& s : sales) {
        if (s.isRefunded || s.dayKey < cutoff) continue;
        fs.saleCount++;
        fs.totalSalesCents += s.totalCents;
        fs.cogsCents += s.cogsCents;
        if (s.profitIsEstimate) fs.profitIsEstimate = true;
        switch (s.paymentMethod) {
            case PaymentMethod::Cash:         fs.cashSalesCents += s.totalCents; break;
            case PaymentMethod::Telebirr:     fs.telebirrSalesCents += s.totalCents; break;
            case PaymentMethod::CbeBirr:      fs.cbeSalesCents += s.totalCents; break;
            case PaymentMethod::BankTransfer: fs.bankSalesCents += s.totalCents; break;
            case PaymentMethod::Credit:       fs.creditSalesCents += s.totalCents; break;
            case PaymentMethod::Other:        fs.otherSalesCents += s.totalCents; break;
        }
    }
    for (const auto& ce : creditLedger) {
        if (!ce.isVoided && ce.type == CreditEntryType::Repayment && ce.timestamp.substr(0, 10) >= cutoff) {
            fs.creditRepaymentsCents += ce.amountCents;
        }
    }
    for (const auto& ex : expenses) {
        if (!ex.isVoided && ex.dayKey >= cutoff) fs.operatingExpensesCents += ex.amountCents;
    }
    for (const auto& t : transactions) {
        if (!t.isVoided && t.type == StockMoveType::PurchaseReceive && t.timestamp.substr(0, 10) >= cutoff) {
            fs.purchaseExpensesCents += MoneyCents::fromDouble(t.quantityChange * t.unitPrice);
        }
    }
    fs.grossProfitCents = fs.totalSalesCents - fs.cogsCents;
    fs.netProfitCents = fs.grossProfitCents - fs.operatingExpensesCents;
    const MoneyCents::Cents dailyFixed = settings.monthlyFixedCostCents / 30;
    fs.dailyBreakEvenTargetCents = dailyFixed + (lookbackDays == 1 ? fs.operatingExpensesCents : 0);
    return fs;
}

bool Inventory::isCashBufferLow(MoneyCents::Cents proposedExpenseCents) const {
    const auto today = getFinancialSummary(1);
    const MoneyCents::Cents cashIn = today.cashSalesCents + today.creditRepaymentsCents;
    if (cashIn <= 0) return false;
    const MoneyCents::Cents netAfter = (cashIn - today.operatingExpensesCents) - proposedExpenseCents;
    return netAfter < MoneyCents::percentOf(cashIn, 20.0);
}

// --- USERS, AUTH, RBAC & AUDIT ---
const std::vector<UserAccount>& Inventory::getUsers() const { return users; }
const UserAccount* Inventory::getCurrentUser() const {
    if (currentUserId <= 0) return nullptr;
    for (const auto& u : users) if (u.id == currentUserId) return &u;
    return nullptr;
}

bool Inventory::login(const std::string& username, const std::string& password, std::string& error) {
    error.clear();
    ensureDefaultAdmin();
    const std::string uk = toLowerCopy(trimCopy(username));
    for (const auto& u : users) {
        if (toLowerCopy(u.username) == uk) {
            if (!u.active) { error = "This account is deactivated."; return false; }
            if (SecurityUtil::hashPassword(u.salt, password) != u.passwordHash) {
                error = "Invalid username or password.";
                return false;
            }
            currentUserId = u.id;
            recordAudit("LOGIN", u.username + " signed in");
            return true;
        }
    }
    error = "Invalid username or password.";
    return false;
}

void Inventory::logout() {
    if (currentUserId > 0) recordAudit("LOGOUT", activeActorName() + " signed out");
    currentUserId = 0;
}

bool Inventory::hasPermission(Permission perm) const {
    const UserAccount* u = getCurrentUser();
    if (!u) return true; // CLI / automated tests without active login
    if (u->role == UserRole::Admin) return true;
    if (u->role == UserRole::Manager) {
        return perm != Permission::ManageUsers && perm != Permission::ManageBackups;
    }
    // Cashier
    switch (perm) {
        case Permission::ViewDashboard:
        case Permission::UsePOS:
        case Permission::ManageCustomers:
        case Permission::ViewReports:
            return true;
        default:
            return false;
    }
}

bool Inventory::addUser(const std::string& username, const std::string& fullName,
                        const std::string& password, UserRole role, std::string& error) {
    error.clear();
    const std::string u = trimCopy(username);
    if (u.empty()) { error = "Username is required."; return false; }
    if (password.size() < 4) { error = "Password must be at least 4 characters."; return false; }
    for (const auto& ex : users) {
        if (toLowerCopy(ex.username) == toLowerCopy(u)) { error = "Username already exists."; return false; }
    }
    UserAccount acc;
    acc.id = nextUserId++;
    acc.username = u;
    acc.fullName = trimCopy(fullName).empty() ? u : trimCopy(fullName);
    acc.salt = "inv_salt_" + std::to_string(acc.id) + "_" + u;
    acc.passwordHash = SecurityUtil::hashPassword(acc.salt, password);
    acc.role = role;
    acc.active = true;
    users.push_back(acc);
    recordAudit("ADD_USER", u + " (" + roleLabel(role) + ")");
    return true;
}

bool Inventory::resetUserPassword(int userId, const std::string& newPassword, std::string& error) {
    error.clear();
    if (newPassword.size() < 4) { error = "Password must be at least 4 characters."; return false; }
    for (auto& u : users) {
        if (u.id == userId) {
            u.passwordHash = SecurityUtil::hashPassword(u.salt, newPassword);
            recordAudit("RESET_PWD", u.username);
            return true;
        }
    }
    error = "User not found.";
    return false;
}

bool Inventory::setUserActive(int userId, bool active, std::string& error) {
    error.clear();
    for (auto& u : users) {
        if (u.id == userId) {
            if (!active && u.role == UserRole::Admin && u.id == currentUserId) {
                error = "Cannot deactivate the currently signed-in admin.";
                return false;
            }
            u.active = active;
            recordAudit(active ? "ENABLE_USER" : "DISABLE_USER", u.username);
            return true;
        }
    }
    error = "User not found.";
    return false;
}

const std::vector<AuditEntry>& Inventory::getAuditLog() const { return auditLog; }
void Inventory::recordAudit(const std::string& action, const std::string& detail) {
    AuditEntry ae;
    ae.id = nextAuditId++;
    ae.timestamp = currentTimestamp();
    const UserAccount* u = getCurrentUser();
    ae.username = u ? u->username : "system";
    ae.role = u ? roleLabel(u->role) : "System";
    ae.action = action;
    ae.detail = stripNewlines(detail);
    auditLog.insert(auditLog.begin(), ae);
    if (auditLog.size() > 1500) auditLog.resize(1500);
}

// --- SETTINGS ---
const AppSettings& Inventory::getSettings() const { return settings; }
void Inventory::setSettings(const AppSettings& ns) {
    settings = ns;
    settings.businessName = trimCopy(settings.businessName).empty() ? "Invento Store" : trimCopy(settings.businessName);
    settings.currency = trimCopy(settings.currency).empty() ? "ETB" : trimCopy(settings.currency);
    settings.taxRatePct = std::clamp(settings.taxRatePct, 0.0, 50.0);
    if (settings.defaultMinStock < 0) settings.defaultMinStock = 5;
    if (settings.defaultReorderTarget < 1) settings.defaultReorderTarget = 10;
    if (settings.monthlyFixedCostCents < 0) settings.monthlyFixedCostCents = 0;
}

// --- ATOMIC PERSISTENCE ---
bool Inventory::saveToFile(const std::string& filename, std::string& error) const {
    std::ostringstream out;
    for (const Node* c = head; c; c = c->next) {
        const auto& it = c->data;
        out << it.itemCode << ',' << escapeCsv(it.itemName) << ',' << it.quantity << ',' << it.price << ','
            << escapeCsv(it.sku) << ',' << escapeCsv(it.category) << ',' << escapeCsv(it.unit) << ','
            << it.costPrice << ',' << it.supplierId << ',' << it.minStockLevel << ','
            << escapeCsv(it.barcode) << ',' << escapeCsv(it.expiryDate) << ',' << escapeCsv(it.location) << ','
            << escapeCsv(it.description) << ',' << escapeCsv(it.batchNumber) << ','
            << escapeCsv(encodeLocations(it.locationStocks)) << '\n';
    }
    return SecurityUtil::writeFileAtomic(filename, out.str(), error);
}

bool Inventory::loadFromFile(const std::string& filename, std::string& error) {
    error.clear();
    std::ifstream in(filename);
    if (!in) { error = "File not found: " + filename; return false; }
    clear();
    std::string line;
    Node* tail = nullptr;
    while (std::getline(in, line)) {
        if (trimCopy(line).empty()) continue;
        const auto c = parseCsvLine(line);
        if (c.size() < 4) continue;
        InventoryItem it;
        if (!parseIntSafe(c[0], it.itemCode) || it.itemCode <= 0) continue;
        it.itemName = trimCopy(c[1]);
        if (it.itemName.empty() || !parseIntSafe(c[2], it.quantity) || it.quantity < 0 || !parseDoubleSafe(c[3], it.price) || it.price < 0.0) continue;
        if (c.size() >= 5)  it.sku = c[4];
        if (c.size() >= 6)  it.category = c[5];
        if (c.size() >= 7)  it.unit = c[6];
        if (c.size() >= 8)  parseDoubleSafe(c[7], it.costPrice);
        if (c.size() >= 9)  parseIntSafe(c[8], it.supplierId);
        if (c.size() >= 10) parseIntSafe(c[9], it.minStockLevel);
        if (c.size() >= 11) it.barcode = c[10];
        if (c.size() >= 12) it.expiryDate = c[11];
        if (c.size() >= 13) it.location = c[12];
        if (c.size() >= 14) it.description = c[13];
        if (c.size() >= 15) it.batchNumber = c[14];
        if (c.size() >= 16) it.locationStocks = decodeLocations(c[15]);
        fillDefaults(it);
        if (findNodeByCode(it.itemCode)) continue;
        Node* n = new Node{it, nullptr};
        if (!head) { head = n; tail = n; } else { tail->next = n; tail = n; }
    }
    rebuildIndexes();
    return true;
}

bool Inventory::saveSuppliers(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& s : suppliers)
        o << s.id << ',' << escapeCsv(s.name) << ',' << escapeCsv(s.contactPerson) << ',' << escapeCsv(s.phone)
          << ',' << escapeCsv(s.email) << ',' << escapeCsv(s.address) << ',' << escapeCsv(s.hub) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadSuppliers(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    suppliers.clear(); nextSupplierId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size() < 2) continue;
        Supplier s; if (!parseIntSafe(c[0], s.id) || s.id <= 0) continue;
        s.name = c[1];
        if (c.size() >= 3) s.contactPerson = c[2];
        if (c.size() >= 4) s.phone = c[3];
        if (c.size() >= 5) s.email = c[4];
        if (c.size() >= 6) s.address = c[5];
        if (c.size() >= 7) s.hub = c[6];
        suppliers.push_back(s); nextSupplierId = std::max(nextSupplierId, s.id + 1);
    }
    return true;
}

bool Inventory::saveTransactions(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& t : transactions)
        o << t.id << ',' << escapeCsv(t.timestamp) << ',' << t.itemCode << ',' << escapeCsv(t.itemName) << ','
          << static_cast<int>(t.type) << ',' << t.quantityChange << ',' << t.balanceAfter << ',' << t.unitPrice << ','
          << escapeCsv(t.note) << ',' << (t.isVoided ? 1 : 0) << ',' << escapeCsv(t.actor) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadTransactions(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    transactions.clear(); nextTxId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size() < 8) continue;
        StockTransaction t; int ti=0, v=0;
        if (!parseIntSafe(c[0],t.id)||!parseIntSafe(c[2],t.itemCode)||!parseIntSafe(c[4],ti)||!parseIntSafe(c[5],t.quantityChange)||!parseIntSafe(c[6],t.balanceAfter)||!parseDoubleSafe(c[7],t.unitPrice)) continue;
        t.timestamp=c[1]; t.itemName=c[3]; t.type=static_cast<StockMoveType>(ti);
        if (c.size()>=9) t.note=c[8];
        if (c.size()>=10 && parseIntSafe(c[9],v)) t.isVoided=(v!=0);
        if (c.size()>=11) t.actor=c[10];
        transactions.push_back(t); nextTxId = std::max(nextTxId, t.id + 1);
    }
    return true;
}

bool Inventory::savePurchaseOrders(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& po : purchaseOrders) {
        o << "PO," << po.id << ',' << escapeCsv(po.orderNumber) << ',' << po.supplierId << ',' << escapeCsv(po.orderDate)
          << ',' << static_cast<int>(po.status) << ',' << escapeCsv(po.note) << '\n';
        for (const auto& li : po.items)
            o << "LI," << po.id << ',' << li.itemCode << ',' << escapeCsv(li.itemName) << ',' << li.orderedQty << ',' << li.receivedQty << ',' << li.unitCost << '\n';
    }
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadPurchaseOrders(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    purchaseOrders.clear(); nextPoId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.empty()) continue;
        if (c[0]=="PO" && c.size()>=6) {
            PurchaseOrder po; int st=0;
            if (!parseIntSafe(c[1],po.id)||!parseIntSafe(c[3],po.supplierId)||!parseIntSafe(c[5],st)) continue;
            po.orderNumber=c[2]; po.orderDate=c[4]; po.status=static_cast<POStatus>(st); if (c.size()>=7) po.note=c[6];
            purchaseOrders.push_back(po); nextPoId = std::max(nextPoId, po.id + 1);
        } else if (c[0]=="LI" && c.size()>=7) {
            int poId=0; PurchaseOrderItem li;
            if (!parseIntSafe(c[1],poId)||!parseIntSafe(c[2],li.itemCode)||!parseIntSafe(c[4],li.orderedQty)||!parseIntSafe(c[5],li.receivedQty)||!parseDoubleSafe(c[6],li.unitCost)) continue;
            li.itemName=c[3];
            for (auto& po : purchaseOrders) if (po.id==poId) { po.items.push_back(li); break; }
        }
    }
    return true;
}

bool Inventory::saveCustomers(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& c : customers)
        o << c.id << ',' << escapeCsv(c.name) << ',' << escapeCsv(c.phone) << ',' << escapeCsv(c.address) << ','
          << escapeCsv(c.notes) << ',' << c.debtCents << ',' << escapeCsv(c.promiseDate) << ','
          << c.onTimeCount << ',' << c.lateCount << ',' << (c.isArchived?1:0) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadCustomers(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    customers.clear(); nextCustomerId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size()<2) continue;
        Customer cu; int ar=0;
        if (!parseIntSafe(c[0],cu.id)||cu.id<=0) continue;
        cu.name=c[1]; if (c.size()>=3) cu.phone=c[2]; if (c.size()>=4) cu.address=c[3]; if (c.size()>=5) cu.notes=c[4];
        if (c.size()>=6) parseLongLongSafe(c[5],cu.debtCents);
        if (c.size()>=7) cu.promiseDate=c[6];
        if (c.size()>=8) parseIntSafe(c[7],cu.onTimeCount);
        if (c.size()>=9) parseIntSafe(c[8],cu.lateCount);
        if (c.size()>=10 && parseIntSafe(c[9],ar)) cu.isArchived=(ar!=0);
        customers.push_back(cu); nextCustomerId = std::max(nextCustomerId, cu.id + 1);
    }
    return true;
}

bool Inventory::saveCreditLedger(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& e : creditLedger)
        o << e.id << ',' << e.customerId << ',' << escapeCsv(e.timestamp) << ',' << static_cast<int>(e.type) << ','
          << e.amountCents << ',' << e.balanceAfterCents << ',' << escapeCsv(e.paymentMethod) << ','
          << escapeCsv(e.reference) << ',' << (e.isVoided?1:0) << ',' << escapeCsv(e.actor) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadCreditLedger(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    creditLedger.clear(); nextCreditId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size()<6) continue;
        CreditLedgerEntry e; int ty=0, v=0;
        if (!parseIntSafe(c[0],e.id)||!parseIntSafe(c[1],e.customerId)||!parseIntSafe(c[3],ty)||!parseLongLongSafe(c[4],e.amountCents)||!parseLongLongSafe(c[5],e.balanceAfterCents)) continue;
        e.timestamp=c[2]; e.type=static_cast<CreditEntryType>(ty);
        if (c.size()>=7) e.paymentMethod=c[6]; if (c.size()>=8) e.reference=c[7];
        if (c.size()>=9 && parseIntSafe(c[8],v)) e.isVoided=(v!=0);
        if (c.size()>=10) e.actor=c[9];
        creditLedger.push_back(e); nextCreditId = std::max(nextCreditId, e.id + 1);
    }
    return true;
}

bool Inventory::saveSales(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& s : sales) {
        o << "SA," << s.id << ',' << escapeCsv(s.invoiceNumber) << ',' << escapeCsv(s.timestamp) << ','
          << escapeCsv(s.dayKey) << ',' << s.customerId << ',' << escapeCsv(s.customerName) << ','
          << s.subtotalCents << ',' << s.discountCents << ',' << s.taxCents << ',' << s.totalCents << ','
          << s.tenderedCents << ',' << s.changeCents << ',' << s.cogsCents << ',' << (s.profitIsEstimate?1:0) << ','
          << static_cast<int>(s.paymentMethod) << ',' << (s.isRefunded?1:0) << ',' << escapeCsv(s.cashier) << ',' << escapeCsv(s.note) << '\n';
        for (const auto& li : s.items)
            o << "SI," << s.id << ',' << li.itemCode << ',' << escapeCsv(li.itemName) << ',' << escapeCsv(li.unit) << ','
              << li.quantity << ',' << li.unitPriceCents << ',' << li.unitCostCents << ',' << (li.hasCost?1:0) << '\n';
    }
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadSales(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    sales.clear(); nextSaleId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.empty()) continue;
        if (c[0]=="SA" && c.size()>=18) {
            Sale s; int est=0, pm=0, rf=0;
            if (!parseIntSafe(c[1],s.id)||!parseIntSafe(c[5],s.customerId)||!parseLongLongSafe(c[7],s.subtotalCents)||
                !parseLongLongSafe(c[8],s.discountCents)||!parseLongLongSafe(c[9],s.taxCents)||!parseLongLongSafe(c[10],s.totalCents)||
                !parseLongLongSafe(c[11],s.tenderedCents)||!parseLongLongSafe(c[12],s.changeCents)||!parseLongLongSafe(c[13],s.cogsCents)||
                !parseIntSafe(c[14],est)||!parseIntSafe(c[15],pm)||!parseIntSafe(c[16],rf)) continue;
            s.invoiceNumber=c[2]; s.timestamp=c[3]; s.dayKey=c[4]; s.customerName=c[6];
            s.profitIsEstimate=(est!=0); s.paymentMethod=static_cast<PaymentMethod>(pm); s.isRefunded=(rf!=0);
            s.cashier=c[17]; if (c.size()>=19) s.note=c[18];
            sales.push_back(s); nextSaleId = std::max(nextSaleId, s.id + 1);
        } else if (c[0]=="SI" && c.size()>=9) {
            int sid=0, hc=0; SaleItem li;
            if (!parseIntSafe(c[1],sid)||!parseIntSafe(c[2],li.itemCode)||!parseIntSafe(c[5],li.quantity)||
                !parseLongLongSafe(c[6],li.unitPriceCents)||!parseLongLongSafe(c[7],li.unitCostCents)||!parseIntSafe(c[8],hc)) continue;
            li.itemName=c[3]; li.unit=c[4]; li.hasCost=(hc!=0);
            for (auto& s : sales) if (s.id==sid) { s.items.push_back(li); break; }
        }
    }
    return true;
}

bool Inventory::saveExpenses(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& e : expenses)
        o << e.id << ',' << escapeCsv(e.timestamp) << ',' << escapeCsv(e.dayKey) << ',' << static_cast<int>(e.category) << ','
          << e.amountCents << ',' << escapeCsv(e.paymentMethod) << ',' << escapeCsv(e.note) << ',' << (e.isVoided?1:0) << ',' << escapeCsv(e.actor) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadExpenses(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    expenses.clear(); nextExpenseId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size()<7) continue;
        Expense e; int cat=0, v=0;
        if (!parseIntSafe(c[0],e.id)||!parseIntSafe(c[3],cat)||!parseLongLongSafe(c[4],e.amountCents)) continue;
        e.timestamp=c[1]; e.dayKey=c[2]; e.category=static_cast<ExpenseCategory>(cat); e.paymentMethod=c[5]; e.note=c[6];
        if (c.size()>=8 && parseIntSafe(c[7],v)) e.isVoided=(v!=0);
        if (c.size()>=9) e.actor=c[8];
        expenses.push_back(e); nextExpenseId = std::max(nextExpenseId, e.id + 1);
    }
    return true;
}

bool Inventory::saveRegisters(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& r : registerSessions)
        o << r.id << ',' << escapeCsv(r.dayKey) << ',' << escapeCsv(r.openedAt) << ',' << escapeCsv(r.closedAt) << ','
          << (r.isOpen?1:0) << ',' << r.openingBalanceCents << ',' << r.manualCashInCents << ',' << r.manualCashOutCents << ','
          << r.countedClosingCents << ',' << escapeCsv(r.openedBy) << ',' << escapeCsv(r.closedBy) << ',' << escapeCsv(r.note) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadRegisters(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    registerSessions.clear(); nextRegisterId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size()<9) continue;
        CashRegisterSession r; int op=0;
        if (!parseIntSafe(c[0],r.id)||!parseIntSafe(c[4],op)||!parseLongLongSafe(c[5],r.openingBalanceCents)||
            !parseLongLongSafe(c[6],r.manualCashInCents)||!parseLongLongSafe(c[7],r.manualCashOutCents)||!parseLongLongSafe(c[8],r.countedClosingCents)) continue;
        r.dayKey=c[1]; r.openedAt=c[2]; r.closedAt=c[3]; r.isOpen=(op!=0);
        if (c.size()>=10) r.openedBy=c[9]; if (c.size()>=11) r.closedBy=c[10]; if (c.size()>=12) r.note=c[11];
        registerSessions.push_back(r); nextRegisterId = std::max(nextRegisterId, r.id + 1);
    }
    return true;
}

bool Inventory::saveUsers(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& u : users)
        o << u.id << ',' << escapeCsv(u.username) << ',' << escapeCsv(u.fullName) << ',' << escapeCsv(u.salt) << ','
          << escapeCsv(u.passwordHash) << ',' << static_cast<int>(u.role) << ',' << (u.active?1:0) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadUsers(const std::string& fn) {
    std::ifstream in(fn); if (!in) { ensureDefaultAdmin(); return false; }
    users.clear(); nextUserId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size()<7) continue;
        UserAccount u; int r=0, ac=1;
        if (!parseIntSafe(c[0],u.id)||!parseIntSafe(c[5],r)||!parseIntSafe(c[6],ac)) continue;
        u.username=c[1]; u.fullName=c[2]; u.salt=c[3]; u.passwordHash=c[4];
        u.role=static_cast<UserRole>(r); u.active=(ac!=0);
        users.push_back(u); nextUserId = std::max(nextUserId, u.id + 1);
    }
    ensureDefaultAdmin();
    return true;
}

bool Inventory::saveAudit(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    for (const auto& a : auditLog)
        o << a.id << ',' << escapeCsv(a.timestamp) << ',' << escapeCsv(a.username) << ',' << escapeCsv(a.role) << ','
          << escapeCsv(a.action) << ',' << escapeCsv(a.detail) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadAudit(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    auditLog.clear(); nextAuditId = 1; std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l); if (c.size()<6) continue;
        AuditEntry a; if (!parseIntSafe(c[0], a.id)) continue;
        a.timestamp=c[1]; a.username=c[2]; a.role=c[3]; a.action=c[4]; a.detail=c[5];
        auditLog.push_back(a); nextAuditId = std::max(nextAuditId, a.id + 1);
    }
    return true;
}

bool Inventory::saveSettings(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    o << "businessName=" << stripNewlines(settings.businessName) << '\n'
      << "businessAddress=" << stripNewlines(settings.businessAddress) << '\n'
      << "businessPhone=" << stripNewlines(settings.businessPhone) << '\n'
      << "currency=" << stripNewlines(settings.currency) << '\n'
      << "taxRatePct=" << settings.taxRatePct << '\n'
      << "defaultMinStock=" << settings.defaultMinStock << '\n'
      << "defaultReorderTarget=" << settings.defaultReorderTarget << '\n'
      << "monthlyFixedCostCents=" << settings.monthlyFixedCostCents << '\n'
      << "autoSave=" << (settings.autoSave ? 1 : 0) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}
bool Inventory::loadSettings(const std::string& fn) {
    std::ifstream in(fn); if (!in) return false;
    AppSettings s = settings; std::string l;
    while (std::getline(in, l)) {
        const auto eq = l.find('='); if (eq == std::string::npos) continue;
        const std::string k = trimCopy(l.substr(0, eq)), v = trimCopy(l.substr(eq + 1));
        if (k == "businessName") s.businessName = v;
        else if (k == "businessAddress") s.businessAddress = v;
        else if (k == "businessPhone") s.businessPhone = v;
        else if (k == "currency") s.currency = v;
        else if (k == "taxRatePct") parseDoubleSafe(v, s.taxRatePct);
        else if (k == "defaultMinStock") parseIntSafe(v, s.defaultMinStock);
        else if (k == "defaultReorderTarget") parseIntSafe(v, s.defaultReorderTarget);
        else if (k == "monthlyFixedCostCents") parseLongLongSafe(v, s.monthlyFixedCostCents);
        else if (k == "autoSave") s.autoSave = (v != "0");
    }
    setSettings(s);
    return true;
}

bool Inventory::saveAllData(const std::string& productsFile, std::string& err) const {
    if (!saveToFile(productsFile, err)) return false;
    if (!saveSuppliers(siblingDataPath(productsFile, "suppliers.dat"), err)) return false;
    if (!saveTransactions(siblingDataPath(productsFile, "transactions.dat"), err)) return false;
    if (!savePurchaseOrders(siblingDataPath(productsFile, "purchase_orders.dat"), err)) return false;
    if (!saveCustomers(siblingDataPath(productsFile, "customers.dat"), err)) return false;
    if (!saveCreditLedger(siblingDataPath(productsFile, "credit_ledger.dat"), err)) return false;
    if (!saveSales(siblingDataPath(productsFile, "sales.dat"), err)) return false;
    if (!saveExpenses(siblingDataPath(productsFile, "expenses.dat"), err)) return false;
    if (!saveRegisters(siblingDataPath(productsFile, "registers.dat"), err)) return false;
    if (!saveUsers(siblingDataPath(productsFile, "users.dat"), err)) return false;
    if (!saveAudit(siblingDataPath(productsFile, "audit.dat"), err)) return false;
    if (!saveSettings(siblingDataPath(productsFile, "settings.dat"), err)) return false;
    return true;
}

bool Inventory::loadAllData(const std::string& productsFile, std::string& err) {
    loadSettings(siblingDataPath(productsFile, "settings.dat"));
    loadUsers(siblingDataPath(productsFile, "users.dat"));
    loadAudit(siblingDataPath(productsFile, "audit.dat"));
    loadSuppliers(siblingDataPath(productsFile, "suppliers.dat"));
    loadTransactions(siblingDataPath(productsFile, "transactions.dat"));
    loadPurchaseOrders(siblingDataPath(productsFile, "purchase_orders.dat"));
    loadCustomers(siblingDataPath(productsFile, "customers.dat"));
    loadCreditLedger(siblingDataPath(productsFile, "credit_ledger.dat"));
    loadSales(siblingDataPath(productsFile, "sales.dat"));
    loadExpenses(siblingDataPath(productsFile, "expenses.dat"));
    loadRegisters(siblingDataPath(productsFile, "registers.dat"));
    const bool ok = loadFromFile(productsFile, err);
    for (const auto& c : customers) recomputeCustomerDebt(c.id);
    return ok;
}

bool Inventory::importProductsCsv(const std::string& fn, int& importedCount, int& skippedCount, std::string& err) {
    err.clear(); importedCount = 0; skippedCount = 0;
    std::ifstream in(fn); if (!in) { err = "Could not open CSV file."; return false; }
    std::string l;
    while (std::getline(in, l)) {
        if (trimCopy(l).empty()) continue;
        const auto c = parseCsvLine(l);
        if (c.size() < 4) { skippedCount++; continue; }
        InventoryItem it;
        if (!parseIntSafe(c[0], it.itemCode) || it.itemCode <= 0) continue; // header
        it.itemName = trimCopy(c[1]);
        if (it.itemName.empty() || !parseIntSafe(c[2], it.quantity) || it.quantity < 0 || !parseDoubleSafe(c[3], it.price) || it.price < 0.0) { skippedCount++; continue; }
        if (c.size()>=5) it.sku=c[4]; if (c.size()>=6) it.category=c[5]; if (c.size()>=7) it.unit=c[6];
        if (c.size()>=8) parseDoubleSafe(c[7], it.costPrice); if (c.size()>=9) parseIntSafe(c[8], it.supplierId);
        if (c.size()>=10) parseIntSafe(c[9], it.minStockLevel); if (c.size()>=11) it.barcode=c[10];
        if (c.size()>=12) it.expiryDate=c[11]; if (c.size()>=13) it.location=c[12]; if (c.size()>=14) it.description=c[13];
        if (c.size()>=15) it.batchNumber=c[14];
        std::string ae;
        if (addItem(it, ae)) importedCount++; else skippedCount++;
    }
    return true;
}

bool Inventory::exportTransactionsCsv(const std::string& fn, std::string& err) const {
    std::ostringstream o;
    o << "ID,Timestamp,ItemCode,ProductName,Type,QuantityChange,BalanceAfter,UnitPrice,Voided,Actor,Note\n";
    for (const auto& t : transactions)
        o << t.id << ',' << escapeCsv(t.timestamp) << ',' << t.itemCode << ',' << escapeCsv(t.itemName) << ','
          << escapeCsv(stockMoveTypeLabel(t.type)) << ',' << t.quantityChange << ',' << t.balanceAfter << ','
          << t.unitPrice << ',' << (t.isVoided?"YES":"NO") << ',' << escapeCsv(t.actor) << ',' << escapeCsv(t.note) << '\n';
    return SecurityUtil::writeFileAtomic(fn, o.str(), err);
}

bool Inventory::createBackup(const std::string& backupRootDir, std::string& outBackupFolder, std::string& err, int maxKeep) const {
    err.clear();
    try {
        const std::time_t now = std::time(nullptr); std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &now);
#else
        localtime_r(&now, &tm);
#endif
        char stamp[32]{}; std::strftime(stamp, sizeof(stamp), "backup_%Y%m%d_%H%M%S", &tm);
        const fs::path folder = fs::path(backupRootDir) / stamp;
        fs::create_directories(folder);
        if (!saveAllData((folder / "inventory.dat").string(), err)) return false;
        outBackupFolder = folder.string();

        // Prune old automatic backups beyond maxKeep
        if (maxKeep > 0) {
            std::vector<fs::path> dirs;
            for (const auto& e : fs::directory_iterator(backupRootDir)) {
                if (e.is_directory() && e.path().filename().string().rfind("backup_", 0) == 0) dirs.push_back(e.path());
            }
            std::sort(dirs.begin(), dirs.end());
            while (static_cast<int>(dirs.size()) > maxKeep) {
                std::error_code ec;
                fs::remove_all(dirs.front(), ec);
                dirs.erase(dirs.begin());
            }
        }
        return true;
    } catch (const std::exception& ex) { err = ex.what(); return false; }
}

bool Inventory::validateBackupFolder(const std::string& backupFolder, std::string& err) const {
    err.clear();
    const fs::path src(backupFolder);
    if (!fs::exists(src) || !fs::is_directory(src)) { err = "Backup folder does not exist."; return false; }
    if (!fs::exists(src / "inventory.dat")) { err = "Backup folder is missing inventory.dat."; return false; }
    // Quick readability check
    std::ifstream in(src / "inventory.dat");
    if (!in) { err = "Cannot read inventory.dat in backup folder."; return false; }
    return true;
}

bool Inventory::restoreBackup(const std::string& backupFolder, const std::string& productsFile, std::string& err) {
    if (!validateBackupFolder(backupFolder, err)) return false;
    try {
        if (!loadAllData((fs::path(backupFolder) / "inventory.dat").string(), err)) return false;
        return saveAllData(productsFile, err);
    } catch (const std::exception& ex) { err = ex.what(); return false; }
}
