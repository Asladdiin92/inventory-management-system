#include <cstdio>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "Inventory.h"

namespace {

void clearInputStream() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

bool readInt(const char* prompt, int& outValue) {
    std::cout << prompt;
    if (!(std::cin >> outValue)) {
        clearInputStream();
        return false;
    }
    return true;
}

bool readDouble(const char* prompt, double& outValue) {
    std::cout << prompt;
    if (!(std::cin >> outValue)) {
        clearInputStream();
        return false;
    }
    return true;
}

void printHeader() {
    std::cout << "------------------------------------------------------\n";
    std::printf("%-10s | %-20s | %-10s | %-12s\n", "Code", "Name", "Quantity", "Price (ETB)");
    std::cout << "------------------------------------------------------\n";
}

void printItem(const InventoryItem& item) {
    std::printf(
        "%-10d | %-20s | %-10d | %-10.2f\n",
        item.itemCode,
        item.itemName.c_str(),
        item.quantity,
        item.price
    );
}

void showMenu() {
    std::cout << "\n========= Inventory Management System =========\n";
    std::cout << "1. Add New Item\n";
    std::cout << "2. Update Item Details\n";
    std::cout << "3. Delete Item\n";
    std::cout << "4. Search for an Item\n";
    std::cout << "5. Display All Items\n";
    std::cout << "6. Sort Inventory\n";
    std::cout << "7. Exit Program\n";
    std::cout << "=============================================\n";
    std::cout << "Enter your choice: ";
}

void handleAddItem(Inventory& inventory) {
    std::cout << "\n--- Add New Item ---\n";
    InventoryItem item;
    if (!readInt("Enter Item Code: ", item.itemCode)) {
        std::cout << "\nError: Invalid item code.\n";
        return;
    }

    std::cout << "Enter Item Name: ";
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::getline(std::cin, item.itemName);

    if (!readInt("Enter Quantity: ", item.quantity)) {
        std::cout << "\nError: Quantity must be a non-negative integer.\n";
        return;
    }

    if (!readDouble("Enter Price: ", item.price)) {
        std::cout << "\nError: Price must be a non-negative number.\n";
        return;
    }

    std::string error;
    if (!inventory.addItem(item, error)) {
        std::cout << "\nError: " << error << '\n';
        return;
    }

    std::cout << "\nSuccess: Item added to inventory.\n";
}

void handleUpdateItem(Inventory& inventory) {
    if (inventory.isEmpty()) {
        std::cout << "\nCannot update: The inventory is empty.\n";
        return;
    }

    std::cout << "\n--- Update Item Details ---\n";
    int code = 0;
    if (!readInt("Enter the item code to update: ", code)) {
        std::cout << "\nError: Invalid item code.\n";
        return;
    }

    const InventoryItem* existing = inventory.findByCode(code);
    if (existing == nullptr) {
        std::cout << "\nError: Item with code " << code << " not found.\n";
        return;
    }

    std::cout << "Current details:\n";
    printItem(*existing);

    std::cout << "\nWhat do you want to update?\n";
    std::cout << "1. Item Name\n";
    std::cout << "2. Quantity (Stock In/Out)\n";
    std::cout << "3. Price\n";

    int choice = 0;
    if (!readInt("Enter your choice: ", choice)) {
        std::cout << "Invalid choice.\n";
        return;
    }

    std::string error;
    bool ok = false;
    switch (choice) {
        case 1: {
            std::string newName;
            std::cout << "Enter new Item Name: ";
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::getline(std::cin, newName);
            ok = inventory.updateItemName(code, newName, error);
            break;
        }
        case 2: {
            int quantityChange = 0;
            if (!readInt("Enter quantity to add (positive) or remove (negative): ", quantityChange)) {
                std::cout << "Error: Invalid quantity change.\n";
                return;
            }
            ok = inventory.adjustQuantity(code, quantityChange, error);
            break;
        }
        case 3: {
            double newPrice = 0.0;
            if (!readDouble("Enter new Price: ", newPrice)) {
                std::cout << "Error: Price must be a non-negative number.\n";
                return;
            }
            ok = inventory.updatePrice(code, newPrice, error);
            break;
        }
        default:
            std::cout << "Invalid choice.\n";
            return;
    }

    if (!ok) {
        std::cout << "\nError: " << error << '\n';
        return;
    }

    std::cout << "\nSuccess: Item updated.\n";
    if (const InventoryItem* updated = inventory.findByCode(code); updated != nullptr) {
        printItem(*updated);
    }
}

void handleDeleteItem(Inventory& inventory) {
    if (inventory.isEmpty()) {
        std::cout << "\nCannot delete: The inventory is empty.\n";
        return;
    }

    std::cout << "\n--- Delete Item ---\n";
    int code = 0;
    if (!readInt("Enter the item code to delete: ", code)) {
        std::cout << "\nError: Invalid item code.\n";
        return;
    }

    if (!inventory.deleteItem(code)) {
        std::cout << "\nError: Item with code " << code << " not found.\n";
        return;
    }

    std::cout << "\nSuccess: Item with code " << code << " has been deleted.\n";
}

void handleSearchItem(const Inventory& inventory) {
    if (inventory.isEmpty()) {
        std::cout << "\nCannot search: The inventory is empty.\n";
        return;
    }

    std::cout << "\n--- Search for an Item ---\n";
    std::cout << "1. Search by Code\n";
    std::cout << "2. Search by Name\n";

    int choice = 0;
    if (!readInt("Enter your choice: ", choice)) {
        std::cout << "Invalid choice.\n";
        return;
    }

    if (choice == 1) {
        int code = 0;
        if (!readInt("Enter item code to search: ", code)) {
            std::cout << "Invalid item code.\n";
            return;
        }
        const InventoryItem* result = inventory.findByCode(code);
        if (result == nullptr) {
            std::cout << "\nItem not found in inventory.\n";
            return;
        }
        std::cout << "\n--- Item Found ---\n";
        printItem(*result);
    } else if (choice == 2) {
        std::string name;
        std::cout << "Enter item name to search: ";
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::getline(std::cin, name);

        const std::vector<InventoryItem> matches = inventory.searchByName(name, false);
        if (matches.empty()) {
            std::cout << "\nItem not found in inventory.\n";
            return;
        }
        std::cout << "\n--- Item(s) Found ---\n";
        for (const auto& item : matches) {
            printItem(item);
        }
    } else {
        std::cout << "Invalid choice.\n";
    }
}

void handleDisplayInventory(const Inventory& inventory) {
    std::cout << "\n--- Current Inventory ---\n";
    if (inventory.isEmpty()) {
        std::cout << "The inventory is empty.\n";
        return;
    }

    printHeader();
    for (const auto& item : inventory.getAllItems()) {
        printItem(item);
    }
    std::cout << "--------------------------------------------------\n";
}

void handleSortInventory(const Inventory& inventory) {
    if (inventory.isEmpty()) {
        std::cout << "\nCannot sort: The inventory is empty.\n";
        return;
    }

    std::cout << "\n--- Sort Inventory ---\n";
    std::cout << "1. Sort by Quantity (Ascending)\n";
    std::cout << "2. Sort by Price (Ascending)\n";

    int choice = 0;
    if (!readInt("Enter your choice: ", choice)) {
        std::cout << "Invalid choice.\n";
        return;
    }

    SortField field = SortField::None;
    if (choice == 1) {
        field = SortField::Quantity;
        std::cout << "\n--- Inventory Sorted by Quantity ---\n";
    } else if (choice == 2) {
        field = SortField::Price;
        std::cout << "\n--- Inventory Sorted by Price ---\n";
    } else {
        std::cout << "Invalid choice.\n";
        return;
    }

    printHeader();
    for (const auto& item : inventory.getSortedItems(field, true)) {
        printItem(item);
    }
    std::cout << "--------------------------------------------------\n";
}

} // namespace

int main() {
    Inventory inventory;
    const std::string filename = "inventory.dat";
    std::string error;

    if (inventory.loadFromFile(filename, error)) {
        std::cout << "Inventory successfully loaded from " << filename << '\n';
    } else {
        std::cout << "No existing inventory file found. Starting fresh.\n";
    }

    int choice = 0;
    do {
        showMenu();
        std::cin >> choice;

        if (std::cin.fail()) {
            clearInputStream();
            choice = 0;
        }

        switch (choice) {
            case 1:
                handleAddItem(inventory);
                break;
            case 2:
                handleUpdateItem(inventory);
                break;
            case 3:
                handleDeleteItem(inventory);
                break;
            case 4:
                handleSearchItem(inventory);
                break;
            case 5:
                handleDisplayInventory(inventory);
                break;
            case 6:
                handleSortInventory(inventory);
                break;
            case 7:
                std::cout << "Exiting program. Saving inventory...\n";
                break;
            default:
                std::cout << "Invalid choice. Please try again.\n";
                break;
        }
    } while (choice != 7);

    if (inventory.saveToFile(filename, error)) {
        std::cout << "\nInventory successfully saved to " << filename << '\n';
    } else {
        std::cerr << "\nError: " << error << '\n';
    }

    return 0;
}
