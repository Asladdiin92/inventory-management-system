#ifndef REPORTS_AND_BARCODE_H
#define REPORTS_AND_BARCODE_H

#ifdef _WIN32
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#endif

#include <string>
#include "Inventory.h"

namespace ReportsAndBarcode {

std::string normalizeCode39(const std::string& raw);

bool generatePrintableReportHtml(const Inventory& inventory,
                                 const std::string& outputPath,
                                 std::string& error);

bool generateThermalReceiptHtml(const Inventory& inventory,
                                const Sale& sale,
                                int widthMm,
                                const std::string& outputPath,
                                std::string& error);

bool generateInvoiceHtml(const Inventory& inventory,
                         const Sale& sale,
                         const std::string& outputPath,
                         std::string& error);

bool generateFinancialReportHtml(const Inventory& inventory,
                                 int lookbackDays,
                                 const std::string& outputPath,
                                 std::string& error);

#ifdef _WIN32
void drawCode39Barcode(Gdiplus::Graphics& g,
                       const Gdiplus::RectF& rect,
                       const std::string& code);

bool printBarcodeLabel(HWND owner,
                       const InventoryItem& item,
                       const AppSettings& settings,
                       std::string& error);
#endif

} // namespace ReportsAndBarcode

#endif // REPORTS_AND_BARCODE_H
