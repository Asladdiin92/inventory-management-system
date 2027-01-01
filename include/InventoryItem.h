#ifndef INVENTORY_ITEM_H
#define INVENTORY_ITEM_H

#include <string>
#include <vector>

/**
 * Per-location stock quantity entry for multi-location tracking.
 */
struct LocationStock {
    std::string location;
    int quantity = 0;
};

/**
 * Represents a single product record stored in the inventory.
 * Preserves the original core fields (itemCode, itemName, quantity, price)
 * for full backward compatibility with the CLI and legacy inventory.dat files.
 */
struct InventoryItem {
    int itemCode = 0;
    std::string itemName;
    int quantity = 0;                // Total quantity across all locations
    double price = 0.0;              // Selling price

    // Extended ERP product fields
    std::string sku;                 // Unique SKU (auto-generated if empty)
    std::string category = "General";
    std::string description;
    std::string unit = "pcs";        // Unit of measurement (pcs, kg, box, liter...)
    double costPrice = 0.0;          // Purchase/cost price for COGS & profit
    int supplierId = 0;              // Linked supplier ID (0 = unassigned)
    int minStockLevel = 5;           // Per-product low-stock threshold
    std::string barcode;             // Code 39-compatible barcode value
    std::string expiryDate;          // Optional YYYY-MM-DD
    std::string location = "Main Store"; // Primary display location
    std::string batchNumber;         // Optional batch / lot identifier
    std::vector<LocationStock> locationStocks; // Real multi-location balances
};

/**
 * Node in the singly linked list backing the Inventory container.
 */
struct Node {
    InventoryItem data;
    Node* next = nullptr;
};

#endif // INVENTORY_ITEM_H
