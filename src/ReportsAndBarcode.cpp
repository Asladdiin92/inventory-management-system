#include "ReportsAndBarcode.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
#include <commdlg.h>
#endif

namespace ReportsAndBarcode {

namespace {

const char* code39Pattern(char ch) {
    switch (ch) {
        case '0': return "nnnwwnwnn"; case '1': return "wnnwnnnnw";
        case '2': return "nnwwnnnnw"; case '3': return "wnwwnnnnn";
        case '4': return "nnnwwnnnw"; case '5': return "wnnwwnnnn";
        case '6': return "nnwwwnnnn"; case '7': return "nnnwnnwnw";
        case '8': return "wnnwnnwnn"; case '9': return "nnwwnnwnn";
        case 'A': return "wnnnnwnnw"; case 'B': return "nnwnnwnnw";
        case 'C': return "wnwnnwnnn"; case 'D': return "nnnnwwnnw";
        case 'E': return "wnnnwwnnn"; case 'F': return "nnwnwwnnn";
        case 'G': return "nnnnnwwnw"; case 'H': return "wnnnnwwnn";
        case 'I': return "nnwnnwwnn"; case 'J': return "nnnnwwwnn";
        case 'K': return "wnnnnnnww"; case 'L': return "nnwnnnnww";
        case 'M': return "wnwnnnnwn"; case 'N': return "nnnnwnnww";
        case 'O': return "wnnnwnnwn"; case 'P': return "nnwnwnnwn";
        case 'Q': return "nnnnnnwww"; case 'R': return "wnnnnnwwn";
        case 'S': return "nnwnnnwwn"; case 'T': return "nnnnwnwwn";
        case 'U': return "wwnnnnnnw"; case 'V': return "nwwnnnnnw";
        case 'W': return "wwwnnnnnn"; case 'X': return "nwnnwnnnw";
        case 'Y': return "wwnnwnnnn"; case 'Z': return "nwwnwnnnn";
        case '-': return "nwnnnnwnw"; case '.': return "wwnnnnwnn";
        case ' ': return "nwwnnnwnn"; case '$': return "nwnwnwnnn";
        case '/': return "nwnwnnnwn"; case '+': return "nwnnnwnwn";
        case '%': return "nnnwnwnwn"; case '*': return "nwnnwnwnn";
        default:  return nullptr;
    }
}

std::string htmlEscape(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char ch : raw) {
        switch (ch) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default:  out.push_back(ch); break;
        }
    }
    return out;
}

std::string nowReadable() {
    const std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char buf[40]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmBuf);
    return buf;
}

#ifdef _WIN32
std::wstring toWide(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return L"";
    std::wstring w(static_cast<std::size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}
#endif

} // namespace

std::string normalizeCode39(const std::string& raw) {
    std::string out;
    for (unsigned char ch : raw) {
        const char up = static_cast<char>(std::toupper(ch));
        if (up != '*' && code39Pattern(up) != nullptr) out.push_back(up);
    }
    return out.empty() ? "INV00001" : out;
}

bool generatePrintableReportHtml(const Inventory& inventory,
                                 const std::string& outputPath,
                                 std::string& error) {
    const AppSettings& cfg = inventory.getSettings();
    const std::string& cur = cfg.currency;
    const auto items = inventory.getSortedItems(SortField::Code, true);
    const auto lowItems = inventory.getLowStockItems();
    const auto expiring = inventory.getExpiringItems(30);

    std::ostringstream out;
    out << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"UTF-8\">"
        << "<title>" << htmlEscape(cfg.businessName) << " — Inventory Report</title><style>"
        << "body{font-family:'Segoe UI',Arial,sans-serif;background:#F5F7FB;color:#172033;margin:0;padding:28px;}"
        << ".sheet{max-width:1080px;margin:0 auto;background:#fff;border:1px solid #E2E8F0;border-radius:12px;padding:30px;}"
        << ".hdr{display:flex;justify-content:space-between;align-items:flex-start;border-bottom:2px solid #4F46E5;padding-bottom:14px;margin-bottom:22px;}"
        << "h1{margin:0;font-size:22px;} .meta{color:#64748B;font-size:12.5px;margin-top:4px;}"
        << ".btn{background:#4F46E5;color:#fff;border:none;border-radius:8px;padding:9px 16px;font-weight:600;cursor:pointer;}"
        << ".kpis{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:22px;}"
        << ".kpi{border:1px solid #E2E8F0;border-radius:10px;padding:12px 14px;background:#F8FAFC;}"
        << ".lbl{font-size:11px;font-weight:700;color:#64748B;text-transform:uppercase;} .val{font-size:18px;font-weight:700;margin-top:5px;}"
        << "h2{font-size:15px;margin:22px 0 8px;} table{width:100%;border-collapse:collapse;font-size:12px;}"
        << "th{background:#F1F5F9;color:#475569;text-align:left;padding:8px 9px;border-bottom:1px solid #CBD5E1;}"
        << "td{padding:7px 9px;border-bottom:1px solid #EDF2F7;} .num{text-align:right;font-variant-numeric:tabular-nums;}"
        << ".b{display:inline-block;padding:2px 8px;border-radius:99px;font-size:10.5px;font-weight:700;}"
        << ".ok{background:#DCFCE7;color:#15803D;} .low{background:#FEF3C7;color:#B45309;} .out{background:#FEE2E2;color:#B91C1C;}"
        << "@media print{body{background:#fff;padding:0;}.sheet{border:none;}.btn{display:none;}}"
        << "</style></head><body><div class=\"sheet\"><div class=\"hdr\"><div><h1>" << htmlEscape(cfg.businessName)
        << " — Inventory &amp; Valuation Report</h1><div class=\"meta\">" << nowReadable()
        << " &bull; Currency: " << htmlEscape(cur) << " &bull; Products: " << items.size() << "</div></div>"
        << "<button class=\"btn\" onclick=\"window.print()\">Print / Save PDF</button></div>";

    out << "<div class=\"kpis\">"
        << "<div class=\"kpi\"><div class=\"lbl\">Stock Cost</div><div class=\"val\">" << MoneyCents::formatWithCurrency(cur, MoneyCents::fromDouble(inventory.getTotalCostValue())) << "</div></div>"
        << "<div class=\"kpi\"><div class=\"lbl\">Stock Value</div><div class=\"val\">" << MoneyCents::formatWithCurrency(cur, MoneyCents::fromDouble(inventory.getTotalValue())) << "</div></div>"
        << "<div class=\"kpi\"><div class=\"lbl\">Potential Profit</div><div class=\"val\" style=\"color:#16A34A\">" << MoneyCents::formatWithCurrency(cur, MoneyCents::fromDouble(inventory.getPotentialProfit())) << "</div></div>"
        << "<div class=\"kpi\"><div class=\"lbl\">Low / Out</div><div class=\"val\" style=\"color:#DC2626\">" << lowItems.size() << "</div></div></div>";

    out << "<h2>Complete Inventory</h2><table><thead><tr><th>SKU</th><th>Product</th><th>Batch / Exp</th><th>Locations</th>"
        << "<th class=\"num\">Qty</th><th class=\"num\">Cost</th><th class=\"num\">Sell</th><th class=\"num\">Value</th><th>Status</th></tr></thead><tbody>";
    for (const auto& it : items) {
        const char* cls = it.quantity == 0 ? "out" : (it.quantity <= it.minStockLevel ? "low" : "ok");
        const char* st = it.quantity == 0 ? "Out" : (it.quantity <= it.minStockLevel ? "Low" : "OK");
        std::string locs;
        for (std::size_t i = 0; i < it.locationStocks.size(); ++i) {
            if (i > 0) locs += ", ";
            locs += it.locationStocks[i].location + ":" + std::to_string(it.locationStocks[i].quantity);
        }
        out << "<tr><td>" << htmlEscape(it.sku) << "</td><td><b>" << htmlEscape(it.itemName) << "</b></td>"
            << "<td>" << htmlEscape(it.batchNumber.empty() ? "-" : it.batchNumber) << " / " << htmlEscape(it.expiryDate.empty() ? "-" : it.expiryDate) << "</td>"
            << "<td>" << htmlEscape(locs) << "</td>"
            << "<td class=\"num\">" << it.quantity << " " << htmlEscape(it.unit) << "</td>"
            << "<td class=\"num\">" << MoneyCents::formatWithCurrency(cur, MoneyCents::fromDouble(it.costPrice)) << "</td>"
            << "<td class=\"num\">" << MoneyCents::formatWithCurrency(cur, MoneyCents::fromDouble(it.price)) << "</td>"
            << "<td class=\"num\"><b>" << MoneyCents::formatWithCurrency(cur, MoneyCents::fromDouble(it.price * it.quantity)) << "</b></td>"
            << "<td><span class=\"b " << cls << "\">" << st << "</span></td></tr>";
    }
    out << "</tbody></table>";

    if (!expiring.empty()) {
        out << "<h2>Expiry Alerts (Next 30 Days)</h2><table><thead><tr><th>SKU</th><th>Product</th><th>Batch</th><th>Expiry</th><th class=\"num\">Days Left</th></tr></thead><tbody>";
        for (const auto& it : expiring) {
            out << "<tr><td>" << htmlEscape(it.sku) << "</td><td>" << htmlEscape(it.itemName) << "</td>"
                << "<td>" << htmlEscape(it.batchNumber) << "</td><td>" << htmlEscape(it.expiryDate) << "</td>"
                << "<td class=\"num\">" << Inventory::daysUntilExpiry(it.expiryDate) << "</td></tr>";
        }
        out << "</tbody></table>";
    }
    out << "</div></body></html>\n";
    return SecurityUtil::writeFileAtomic(outputPath, out.str(), error);
}

bool generateThermalReceiptHtml(const Inventory& inventory,
                                const Sale& sale,
                                int widthMm,
                                const std::string& outputPath,
                                std::string& error) {
    const AppSettings& cfg = inventory.getSettings();
    const std::string& cur = cfg.currency;
    const int safeW = (widthMm <= 62) ? 58 : 80;

    std::ostringstream out;
    out << "<!DOCTYPE html><html><head><meta charset=\"UTF-8\"><title>" << htmlEscape(sale.invoiceNumber)
        << " Receipt (" << safeW << "mm)</title><style>"
        << "body{font-family:'Consolas','Courier New',monospace;background:#f3f4f6;margin:0;padding:18px;}"
        << ".rcpt{width:" << safeW << "mm;margin:0 auto;background:#fff;padding:10px 12px;box-shadow:0 2px 10px rgba(0,0,0,.08);font-size:" << (safeW == 58 ? 10.5 : 12.0) << "px;color:#111;}"
        << ".c{text-align:center;} .b{font-weight:700;} .hr{border-top:1px dashed #666;margin:7px 0;}"
        << ".row{display:flex;justify-content:space-between;margin:2px 0;}"
        << ".btn{display:block;margin:12px auto 0;padding:8px 16px;background:#4F46E5;color:#fff;border:none;border-radius:6px;cursor:pointer;font-family:'Segoe UI',sans-serif;}"
        << "@page{size:" << safeW << "mm auto;margin:2mm;} @media print{body{background:#fff;padding:0;}.rcpt{box-shadow:none;width:100%;}.btn{display:none;}}"
        << "</style></head><body><div class=\"rcpt\">"
        << "<div class=\"c b\" style=\"font-size:1.2em\">" << htmlEscape(cfg.businessName) << "</div>"
        << "<div class=\"c\">" << htmlEscape(cfg.businessAddress) << "</div>"
        << "<div class=\"c\">" << htmlEscape(cfg.businessPhone) << "</div>"
        << "<div class=\"hr\"></div>"
        << "<div class=\"row\"><span>Invoice:</span><span class=\"b\">" << htmlEscape(sale.invoiceNumber) << "</span></div>"
        << "<div class=\"row\"><span>Date:</span><span>" << htmlEscape(sale.timestamp) << "</span></div>"
        << "<div class=\"row\"><span>Cashier:</span><span>" << htmlEscape(sale.cashier) << "</span></div>"
        << "<div class=\"row\"><span>Customer:</span><span>" << htmlEscape(sale.customerName) << "</span></div>";
    if (sale.isRefunded) out << "<div class=\"c b\" style=\"color:#DC2626;margin:4px 0\">*** REFUNDED / VOID ***</div>";
    out << "<div class=\"hr\"></div>";
    for (const auto& li : sale.items) {
        out << "<div class=\"b\">" << htmlEscape(li.itemName) << "</div>"
            << "<div class=\"row\"><span>" << li.quantity << " x " << MoneyCents::formatPlain(li.unitPriceCents) << "</span>"
            << "<span>" << MoneyCents::formatPlain(li.unitPriceCents * li.quantity) << "</span></div>";
    }
    out << "<div class=\"hr\"></div>"
        << "<div class=\"row\"><span>Subtotal</span><span>" << MoneyCents::formatWithCurrency(cur, sale.subtotalCents) << "</span></div>";
    if (sale.discountCents > 0)
        out << "<div class=\"row\"><span>Discount</span><span>-" << MoneyCents::formatWithCurrency(cur, sale.discountCents) << "</span></div>";
    if (sale.taxCents > 0)
        out << "<div class=\"row\"><span>Tax</span><span>" << MoneyCents::formatWithCurrency(cur, sale.taxCents) << "</span></div>";
    out << "<div class=\"row b\" style=\"font-size:1.12em;margin-top:4px\"><span>TOTAL</span><span>" << MoneyCents::formatWithCurrency(cur, sale.totalCents) << "</span></div>"
        << "<div class=\"row\"><span>Method</span><span>" << htmlEscape(Inventory::paymentMethodLabel(sale.paymentMethod)) << "</span></div>";
    if (sale.paymentMethod == PaymentMethod::Cash) {
        out << "<div class=\"row\"><span>Tendered</span><span>" << MoneyCents::formatWithCurrency(cur, sale.tenderedCents) << "</span></div>"
            << "<div class=\"row b\"><span>Change</span><span>" << MoneyCents::formatWithCurrency(cur, sale.changeCents) << "</span></div>";
    }
    out << "<div class=\"hr\"></div><div class=\"c\">Thank you for your business!</div>"
        << "<div class=\"c\" style=\"font-size:.85em;color:#666\">" << safeW << "mm Thermal Receipt</div></div>"
        << "<button class=\"btn\" onclick=\"window.print()\">Print Receipt</button></body></html>\n";
    return SecurityUtil::writeFileAtomic(outputPath, out.str(), error);
}

bool generateInvoiceHtml(const Inventory& inventory,
                         const Sale& sale,
                         const std::string& outputPath,
                         std::string& error) {
    const AppSettings& cfg = inventory.getSettings();
    const std::string& cur = cfg.currency;
    const char* statusLabel = sale.isRefunded ? "REFUNDED" : (sale.paymentMethod == PaymentMethod::Credit ? "CREDIT DUE" : "PAID");
    const char* statusColor = sale.isRefunded ? "#DC2626" : (sale.paymentMethod == PaymentMethod::Credit ? "#D97706" : "#16A34A");

    std::ostringstream out;
    out << "<!DOCTYPE html><html><head><meta charset=\"UTF-8\"><title>Invoice " << htmlEscape(sale.invoiceNumber) << "</title><style>"
        << "body{font-family:'Segoe UI',Arial,sans-serif;background:#F5F7FB;color:#172033;margin:0;padding:28px;}"
        << ".inv{max-width:780px;margin:0 auto;background:#fff;border:1px solid #E2E8F0;border-radius:12px;padding:34px;}"
        << ".top{display:flex;justify-content:space-between;align-items:flex-start;border-bottom:2px solid #4F46E5;padding-bottom:18px;}"
        << ".st{display:inline-block;padding:4px 12px;border-radius:99px;font-size:12px;font-weight:700;color:#fff;background:" << statusColor << ";}"
        << ".meta{display:flex;justify-content:space-between;margin:20px 0;font-size:13px;}"
        << "table{width:100%;border-collapse:collapse;margin-top:12px;font-size:13px;}"
        << "th{background:#F1F5F9;padding:10px;text-align:left;border-bottom:1px solid #CBD5E1;}"
        << "td{padding:10px;border-bottom:1px solid #EDF2F7;} .num{text-align:right;}"
        << ".tot{width:290px;margin:18px 0 0 auto;font-size:13.5px;} .tot div{display:flex;justify-content:space-between;padding:5px 0;}"
        << ".grand{font-size:17px;font-weight:700;border-top:2px solid #172033;margin-top:6px;padding-top:8px;}"
        << ".btn{margin-top:22px;background:#4F46E5;color:#fff;border:none;border-radius:8px;padding:10px 18px;font-weight:600;cursor:pointer;}"
        << "@media print{body{background:#fff;padding:0;}.inv{border:none;}.btn{display:none;}}"
        << "</style></head><body><div class=\"inv\">"
        << "<div class=\"top\"><div><h1 style=\"margin:0;font-size:22px\">" << htmlEscape(cfg.businessName) << "</h1>"
        << "<div style=\"color:#64748B;font-size:12.5px\">" << htmlEscape(cfg.businessAddress) << " &bull; " << htmlEscape(cfg.businessPhone) << "</div></div>"
        << "<div style=\"text-align:right\"><div style=\"font-size:20px;font-weight:700;color:#4F46E5\">INVOICE</div>"
        << "<div style=\"font-weight:700\">" << htmlEscape(sale.invoiceNumber) << "</div><span class=\"st\">" << statusLabel << "</span></div></div>"
        << "<div class=\"meta\"><div><b>Bill To:</b><br>" << htmlEscape(sale.customerName) << "</div>"
        << "<div style=\"text-align:right\"><b>Date:</b> " << htmlEscape(sale.timestamp)
        << "<br><b>Cashier:</b> " << htmlEscape(sale.cashier)
        << "<br><b>Payment:</b> " << htmlEscape(Inventory::paymentMethodLabel(sale.paymentMethod)) << "</div></div>"
        << "<table><thead><tr><th>#</th><th>Item</th><th class=\"num\">Qty</th><th class=\"num\">Unit Price</th><th class=\"num\">Line Total</th></tr></thead><tbody>";
    for (std::size_t i = 0; i < sale.items.size(); ++i) {
        const auto& li = sale.items[i];
        out << "<tr><td>" << (i + 1) << "</td><td><b>" << htmlEscape(li.itemName) << "</b></td>"
            << "<td class=\"num\">" << li.quantity << " " << htmlEscape(li.unit) << "</td>"
            << "<td class=\"num\">" << MoneyCents::formatWithCurrency(cur, li.unitPriceCents) << "</td>"
            << "<td class=\"num\"><b>" << MoneyCents::formatWithCurrency(cur, li.unitPriceCents * li.quantity) << "</b></td></tr>";
    }
    out << "</tbody></table><div class=\"tot\">"
        << "<div><span>Subtotal</span><span>" << MoneyCents::formatWithCurrency(cur, sale.subtotalCents) << "</span></div>";
    if (sale.discountCents > 0) out << "<div><span>Discount</span><span>-" << MoneyCents::formatWithCurrency(cur, sale.discountCents) << "</span></div>";
    if (sale.taxCents > 0) out << "<div><span>Tax</span><span>" << MoneyCents::formatWithCurrency(cur, sale.taxCents) << "</span></div>";
    out << "<div class=\"grand\"><span>Total</span><span>" << MoneyCents::formatWithCurrency(cur, sale.totalCents) << "</span></div></div>";
    if (!sale.note.empty()) out << "<p style=\"color:#64748B;font-size:12.5px\"><b>Note:</b> " << htmlEscape(sale.note) << "</p>";
    out << "<button class=\"btn\" onclick=\"window.print()\">Print / Save as PDF</button></div></body></html>\n";
    return SecurityUtil::writeFileAtomic(outputPath, out.str(), error);
}

bool generateFinancialReportHtml(const Inventory& inventory,
                                 int lookbackDays,
                                 const std::string& outputPath,
                                 std::string& error) {
    const AppSettings& cfg = inventory.getSettings();
    const std::string& cur = cfg.currency;
    const FinancialSummary fs = inventory.getFinancialSummary(lookbackDays);
    const std::string period = lookbackDays <= 1 ? "Daily (Today)" : (lookbackDays <= 7 ? "Weekly (Last 7 Days)" : "Monthly (Last 30 Days)");

    std::ostringstream out;
    out << "<!DOCTYPE html><html><head><meta charset=\"UTF-8\"><title>Financial Report — " << period << "</title><style>"
        << "body{font-family:'Segoe UI',Arial,sans-serif;background:#F5F7FB;color:#172033;margin:0;padding:28px;}"
        << ".sheet{max-width:860px;margin:0 auto;background:#fff;border:1px solid #E2E8F0;border-radius:12px;padding:30px;}"
        << "h1{margin:0;font-size:22px;} .sub{color:#64748B;font-size:12.5px;margin:4px 0 18px;}"
        << "table{width:100%;border-collapse:collapse;font-size:13px;margin:12px 0;}"
        << "th,td{padding:9px 10px;border-bottom:1px solid #EDF2F7;text-align:left;} th{background:#F1F5F9;} .num{text-align:right;font-weight:600;}"
        << ".btn{background:#4F46E5;color:#fff;border:none;border-radius:8px;padding:9px 16px;font-weight:600;cursor:pointer;}"
        << "@media print{body{background:#fff;padding:0;}.sheet{border:none;}.btn{display:none;}}"
        << "</style></head><body><div class=\"sheet\"><h1>" << htmlEscape(cfg.businessName) << " — Financial Report</h1>"
        << "<div class=\"sub\">" << period << " &bull; Generated " << nowReadable() << " &bull; " << fs.saleCount << " completed sale(s)</div>"
        << "<button class=\"btn\" onclick=\"window.print()\">Print / Save PDF</button>"
        << "<table><thead><tr><th>Metric</th><th class=\"num\">Amount (" << htmlEscape(cur) << ")</th></tr></thead><tbody>"
        << "<tr><td>Total Sales</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.totalSalesCents) << "</td></tr>"
        << "<tr><td>&nbsp;&nbsp;• Cash Sales</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.cashSalesCents) << "</td></tr>"
        << "<tr><td>&nbsp;&nbsp;• Telebirr</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.telebirrSalesCents) << "</td></tr>"
        << "<tr><td>&nbsp;&nbsp;• CBE Birr</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.cbeSalesCents) << "</td></tr>"
        << "<tr><td>&nbsp;&nbsp;• Bank Transfer</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.bankSalesCents) << "</td></tr>"
        << "<tr><td>&nbsp;&nbsp;• Credit Sales (Receivables)</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.creditSalesCents) << "</td></tr>"
        << "<tr><td>Credit Repayments Collected</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.creditRepaymentsCents) << "</td></tr>"
        << "<tr><td>Cost of Goods Sold (COGS)</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.cogsCents) << "</td></tr>"
        << "<tr><td><b>Gross Profit" << (fs.profitIsEstimate ? " (Estimate)" : "") << "</b></td><td class=\"num\" style=\"color:#16A34A\">" << MoneyCents::formatWithCurrency(cur, fs.grossProfitCents) << "</td></tr>"
        << "<tr><td>Operating Expenses</td><td class=\"num\" style=\"color:#D97706\">" << MoneyCents::formatWithCurrency(cur, fs.operatingExpensesCents) << "</td></tr>"
        << "<tr><td>Stock Purchases (Not Subtracted Twice)</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, fs.purchaseExpensesCents) << "</td></tr>"
        << "<tr><td><b>Net Operating Profit" << (fs.profitIsEstimate ? " (Estimate)" : "") << "</b></td><td class=\"num\" style=\"color:" << (fs.netProfitCents >= 0 ? "#16A34A" : "#DC2626") << "\">" << MoneyCents::formatWithCurrency(cur, fs.netProfitCents) << "</td></tr>"
        << "<tr><td>Total Open Customer Receivables</td><td class=\"num\">" << MoneyCents::formatWithCurrency(cur, inventory.getTotalReceivablesCents()) << "</td></tr>"
        << "</tbody></table></div></body></html>\n";
    return SecurityUtil::writeFileAtomic(outputPath, out.str(), error);
}

#ifdef _WIN32

void drawCode39Barcode(Gdiplus::Graphics& g,
                       const Gdiplus::RectF& rect,
                       const std::string& code) {
    using namespace Gdiplus;
    SolidBrush white(Color(255, 255, 255, 255));
    SolidBrush black(Color(255, 17, 24, 39));
    g.FillRectangle(&white, rect);

    const std::string encoded = "*" + normalizeCode39(code) + "*";
    constexpr float kWideRatio = 2.6f;
    float totalUnits = 20.0f;
    for (std::size_t i = 0; i < encoded.size(); ++i) {
        const char* pat = code39Pattern(encoded[i]);
        if (!pat) continue;
        for (int k = 0; k < 9; ++k) totalUnits += (pat[k] == 'w') ? kWideRatio : 1.0f;
        if (i + 1 < encoded.size()) totalUnits += 1.0f;
    }

    const float unitW = rect.Width / totalUnits;
    float x = rect.X + 10.0f * unitW;
    const float barTop = rect.Y + 4.0f;
    const float barH = std::max(10.0f, rect.Height - 24.0f);

    for (std::size_t i = 0; i < encoded.size(); ++i) {
        const char* pat = code39Pattern(encoded[i]);
        if (!pat) continue;
        for (int k = 0; k < 9; ++k) {
            const float w = ((pat[k] == 'w') ? kWideRatio : 1.0f) * unitW;
            if (k % 2 == 0) g.FillRectangle(&black, x, barTop, w, barH);
            x += w;
        }
        if (i + 1 < encoded.size()) x += unitW;
    }

    FontFamily fam(L"Consolas");
    Font f(&fam, std::max(9.0f, std::min(14.0f, rect.Height * 0.16f)), FontStyleBold, UnitPixel);
    StringFormat fmt; fmt.SetAlignment(StringAlignmentCenter); fmt.SetLineAlignment(StringAlignmentCenter);
    const std::wstring textW = toWide(normalizeCode39(code));
    g.DrawString(textW.c_str(), -1, &f, RectF(rect.X, barTop + barH, rect.Width, rect.Height - (barH + 4.0f)), &fmt, &black);
}

bool printBarcodeLabel(HWND owner,
                       const InventoryItem& item,
                       const AppSettings& settings,
                       std::string& error) {
    error.clear();
    PRINTDLGW pd{}; pd.lStructSize = sizeof(pd); pd.hwndOwner = owner;
    pd.Flags = PD_RETURNDC | PD_NOPAGENUMS | PD_NOSELECTION; pd.nCopies = 1;
    if (!PrintDlgW(&pd)) return false;

    HDC hdc = pd.hDC;
    if (!hdc) { error = "Printer device context unavailable."; return false; }
    DOCINFOW di{}; di.cbSize = sizeof(di); di.lpszDocName = L"Product Barcode Label";
    if (StartDocW(hdc, &di) <= 0 || StartPage(hdc) <= 0) { DeleteDC(hdc); error = "Failed to start print job."; return false; }

    const int dpiX = GetDeviceCaps(hdc, LOGPIXELSX), dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
    const float lx = dpiX * 0.5f, ly = dpiY * 0.5f, lw = dpiX * 3.2f, lh = dpiY * 1.8f;
    {
        Gdiplus::Graphics g(hdc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
        Gdiplus::Pen border(Gdiplus::Color(255, 200, 206, 214), 1.5f);
        g.DrawRectangle(&border, lx, ly, lw, lh);
        Gdiplus::FontFamily fam(L"Segoe UI");
        Gdiplus::Font fB(&fam, dpiY * 0.13f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font fN(&fam, dpiY * 0.16f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font fP(&fam, dpiY * 0.18f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush dk(Gdiplus::Color(255, 17, 24, 39));
        Gdiplus::SolidBrush mu(Gdiplus::Color(255, 100, 116, 139));
        Gdiplus::StringFormat fmt; fmt.SetAlignment(Gdiplus::StringAlignmentCenter); fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap); fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        g.DrawString(toWide(settings.businessName).c_str(), -1, &fB, Gdiplus::RectF(lx+8, ly+dpiY*0.08f, lw-16, dpiY*0.18f), &fmt, &mu);
        g.DrawString(toWide(item.itemName).c_str(), -1, &fN, Gdiplus::RectF(lx+8, ly+dpiY*0.26f, lw-16, dpiY*0.24f), &fmt, &dk);
        drawCode39Barcode(g, Gdiplus::RectF(lx+dpiX*0.14f, ly+dpiY*0.54f, lw-dpiX*0.28f, dpiY*0.84f), item.barcode);
        const std::wstring price = toWide(MoneyCents::formatWithCurrency(settings.currency, MoneyCents::fromDouble(item.price)));
        g.DrawString(price.c_str(), -1, &fP, Gdiplus::RectF(lx+8, ly+dpiY*1.42f, lw-16, dpiY*0.28f), &fmt, &dk);
    }
    EndPage(hdc); EndDoc(hdc); DeleteDC(hdc);
    if (pd.hDevMode) GlobalFree(pd.hDevMode);
    if (pd.hDevNames) GlobalFree(pd.hDevNames);
    return true;
}

#endif // _WIN32

} // namespace ReportsAndBarcode
