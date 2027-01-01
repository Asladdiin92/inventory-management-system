#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0600
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "Inventory.h"
#include "ReportsAndBarcode.h"

namespace {

using Gdiplus::Color;
using Gdiplus::Font;
using Gdiplus::FontFamily;
using Gdiplus::FontStyleBold;
using Gdiplus::FontStyleRegular;
using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::LinearGradientBrush;
using Gdiplus::LineCapRound;
using Gdiplus::LineJoinRound;
using Gdiplus::Pen;
using Gdiplus::PointF;
using Gdiplus::RectF;
using Gdiplus::SmoothingModeAntiAlias;
using Gdiplus::SolidBrush;
using Gdiplus::StringAlignmentCenter;
using Gdiplus::StringAlignmentFar;
using Gdiplus::StringAlignmentNear;
using Gdiplus::StringFormat;
using Gdiplus::StringFormatFlagsNoWrap;
using Gdiplus::StringTrimmingEllipsisCharacter;
using Gdiplus::TextRenderingHintClearTypeGridFit;
using Gdiplus::UnitPixel;

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif

constexpr const wchar_t* kMainCls  = L"InventoCommercialMain";
constexpr const wchar_t* kDlgCls   = L"InventoCommercialDlg";
constexpr UINT_PTR kToastTimerId   = 1;
constexpr int kPageSize            = 18;

namespace fs = std::filesystem;

// Persistent child control IDs
constexpr int IDC_LOGIN_USER   = 901;
constexpr int IDC_LOGIN_PASS   = 902;
constexpr int IDC_SEARCH       = 1001;
constexpr int IDC_POS_DISC     = 1002;
constexpr int IDC_POS_TENDER   = 1003;
constexpr int IDC_POS_CUST     = 1004;
constexpr int IDC_SET_BIZ      = 1010;
constexpr int IDC_SET_ADDR     = 1011;
constexpr int IDC_SET_PHONE    = 1012;
constexpr int IDC_SET_CUR      = 1013;
constexpr int IDC_SET_TAX      = 1014;
constexpr int IDC_SET_MIN      = 1015;
constexpr int IDC_SET_REORD    = 1016;
constexpr int IDC_SET_FIXED    = 1017;

enum AccelId : UINT {
    ACC_ADD = 2001, ACC_SAVE, ACC_SEARCH, ACC_BACKUP, ACC_ESC, ACC_POS
};

// Theme Palette
const Color kBgApp(255, 245, 247, 251);
const Color kBgSide(255, 17, 24, 39);
const Color kBgSideHov(255, 31, 41, 55);
const Color kSideLine(255, 39, 49, 66);
const Color kSideText(255, 203, 213, 225);
const Color kSideMuted(255, 120, 134, 158);
const Color kPrimary(255, 79, 70, 229);
const Color kPrimaryHov(255, 67, 56, 202);
const Color kPrimarySoft(255, 238, 242, 255);
const Color kCard(255, 255, 255, 255);
const Color kBorder(255, 226, 232, 240);
const Color kHair(255, 239, 243, 248);
const Color kTextMain(255, 23, 32, 51);
const Color kTextMuted(255, 100, 116, 139);
const Color kSuccess(255, 22, 163, 74);
const Color kSuccessSoft(255, 220, 252, 231);
const Color kWarning(255, 217, 119, 6);
const Color kWarningSoft(255, 254, 243, 199);
const Color kDanger(255, 220, 38, 38);
const Color kDangerSoft(255, 254, 226, 226);
const Color kNeutralSoft(255, 241, 245, 249);
const Color kTeal(255, 13, 148, 136);
const Color kTealSoft(255, 204, 251, 241);

constexpr COLORREF kRefWhite = RGB(255, 255, 255);
constexpr COLORREF kRefBgApp = RGB(245, 247, 251);
constexpr COLORREF kRefText  = RGB(23, 32, 51);

enum class Page {
    Dashboard, POS, Inventory, Customers, Suppliers, PurchaseOrders, Finance, Reports, Admin
};

enum class StockFilter { All, InStock, LowStock, OutOfStock, Expiring };
enum class ToastKind { Success, Warning, Error, Info };

enum HitKind : int {
    H_NONE = 0,
    H_LOGIN_SUBMIT,
    H_NAV_PAGE, H_LOGOUT, H_AUTOSAVE, H_BACKUP_QUICK, H_BELL, H_TOP_ADD, H_SEARCH_CLEAR,
    // POS
    H_POS_TAB_CHECKOUT, H_POS_TAB_HISTORY, H_POS_ADD_CART, H_POS_CART_PLUS, H_POS_CART_MINUS,
    H_POS_CART_REM, H_POS_CART_CLEAR, H_POS_METHOD, H_POS_TAX_TOGGLE, H_POS_COMPLETE,
    H_SALE_RCPT_58, H_SALE_RCPT_80, H_SALE_INVOICE, H_SALE_REFUND,
    // Inventory
    H_INV_FILTER, H_INV_CAT, H_INV_SORT, H_INV_DIR, H_INV_IMPORT, H_INV_EXPORT,
    H_INV_COUNT, H_INV_TRANSFER, H_INV_PAGE_PREV, H_INV_PAGE_NEXT,
    H_ROW, H_ROW_EDIT, H_ROW_MOVE, H_ROW_BARCODE, H_ROW_SUP_RET, H_ROW_DELETE,
    // Customers
    H_CUST_TAB, H_CUST_ADD, H_CUST_EDIT, H_CUST_REPAY, H_CUST_CREDIT, H_CUST_HISTORY, H_CUST_ARCHIVE,
    // Suppliers
    H_SUP_ADD, H_SUP_EDIT, H_SUP_DEL, H_SUP_FILTER,
    // POs
    H_PO_NEW, H_PO_AUTO, H_PO_RECV_PART, H_PO_RECV_ALL, H_PO_COPY_SMS, H_PO_CANCEL,
    // Finance
    H_FIN_PERIOD, H_FIN_ADD_EXP, H_FIN_VOID_EXP, H_FIN_REG_OPEN, H_FIN_REG_IN, H_FIN_REG_OUT, H_FIN_REG_CLOSE, H_FIN_PRINT,
    // Reports
    H_REP_INV_PDF, H_REP_FIN_DAY, H_REP_FIN_WK, H_REP_FIN_MO, H_REP_CSV_INV, H_REP_CSV_LOW, H_REP_CSV_TX,
    // Admin
    H_ADM_TAB, H_SET_SAVE, H_USR_ADD, H_USR_TOGGLE, H_USR_RESET, H_BK_CREATE, H_BK_RESTORE, H_BK_DEMO, H_BK_OPEN, H_BK_SAVE
};

struct HitZone { RectF rect; HitKind kind = H_NONE; int param = 0; };

struct AppState {
    Inventory inv;
    std::vector<InventoryItem> viewItems;
    std::vector<HitZone> hits;
    std::vector<SaleItem> cart;
    std::vector<int> posCustIds;

    bool loggedIn = false;
    std::wstring loginError;
    Page page = Page::Dashboard;
    int posTab = 0;       // 0=Checkout, 1=Sales History
    int custTab = 0;      // 0=Active, 1=Cleared, 2=Archived
    int finDays = 1;      // 1=Today, 7=Week, 30=Month
    int adminTab = 0;     // 0=Settings, 1=Users, 2=Audit, 3=Backup
    int invPage = 0;      // 0-based pagination
    bool showNotif = false;

    StockFilter stockFilter = StockFilter::All;
    std::string catFilter;
    int supFilterId = 0;
    SortField sortField = SortField::Code;
    bool sortAsc = true;
    std::wstring search;
    int selectedCode = -1;

    PaymentMethod posMethod = PaymentMethod::Cash;
    bool posApplyTax = false;
    int lastSaleId = 0;

    bool isDirty = false;
    bool portableMode = false;
    std::string appDir;
    std::string dataDir;
    std::string backupsDir;
    std::string reportsDir;
    std::string dataFile;
    float scrollY = 0.0f;
    float maxScrollY = 0.0f;
    int hoverIdx = -1;

    std::wstring toast;
    ToastKind toastKind = ToastKind::Success;
    bool toastOn = false;

    HWND hwnd = nullptr;
    HWND hLogUser = nullptr, hLogPass = nullptr;
    HWND hSearch = nullptr;
    HWND hPosDisc = nullptr, hPosTender = nullptr, hPosCust = nullptr;
    HWND hSetBiz = nullptr, hSetAddr = nullptr, hSetPhone = nullptr, hSetCur = nullptr;
    HWND hSetTax = nullptr, hSetMin = nullptr, hSetReord = nullptr, hSetFixed = nullptr;

    HFONT hFontIn = nullptr;
    HBRUSH hBrWhite = nullptr, hBrBg = nullptr, hBrSoft = nullptr;
    int dpi = 96;
};

AppState g;

float S(float px) { return px * static_cast<float>(g.dpi) / 96.0f; }
int SI(int px) { return MulDiv(px, g.dpi, 96); }

std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return L"";
    std::wstring w(static_cast<std::size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

std::string U(const std::wstring& w) {
    if (w.empty()) return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return "";
    std::string s(static_cast<std::size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}

std::wstring getTxt(HWND h) {
    const int n = GetWindowTextLengthW(h);
    if (n <= 0) return L"";
    std::wstring b(static_cast<std::size_t>(n + 1), L'\0');
    GetWindowTextW(h, &b[0], n + 1);
    b.resize(static_cast<std::size_t>(n));
    return b;
}

std::wstring trimW(const std::wstring& s) {
    const auto a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    return s.substr(a, s.find_last_not_of(L" \t\r\n") - a + 1);
}

std::string lowerA(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::wstring money(MoneyCents::Cents c, bool compact = false) {
    return W(MoneyCents::formatWithCurrency(g.inv.getSettings().currency, c, compact));
}
std::wstring moneyD(double d, bool compact = false) { return money(MoneyCents::fromDouble(d), compact); }
std::wstring fmtD(double v) { wchar_t b[64]{}; std::swprintf(b, 64, L"%.2f", v); return b; }

bool parseInt(const std::wstring& s, int& out) {
    const auto t = trimW(s); if (t.empty()) return false;
    try { std::size_t i = 0; const long long v = std::stoll(t, &i); if (i != t.size()) return false; out = static_cast<int>(v); return true; }
    catch (...) { return false; }
}
bool parseDbl(const std::wstring& s, double& out) {
    const auto t = trimW(s); if (t.empty()) return false;
    try { std::size_t i = 0; const double v = std::stod(t, &i); if (i != t.size() || !std::isfinite(v)) return false; out = v; return true; }
    catch (...) { return false; }
}
MoneyCents::Cents parseCents(const std::wstring& s) {
    double d = 0.0; if (!parseDbl(s, d)) return 0; return MoneyCents::fromDouble(std::max(0.0, d));
}

void toast(const std::wstring& msg, ToastKind k = ToastKind::Success) {
    g.toast = msg; g.toastKind = k; g.toastOn = true;
    if (g.hwnd) { SetTimer(g.hwnd, kToastTimerId, 3000, nullptr); InvalidateRect(g.hwnd, nullptr, FALSE); }
}

void copyClipboard(const std::string& text) {
    if (!OpenClipboard(g.hwnd)) return;
    EmptyClipboard();
    const std::wstring w = W(text);
    const std::size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hg) {
        memcpy(GlobalLock(hg), w.c_str(), bytes);
        GlobalUnlock(hg);
        SetClipboardData(CF_UNICODETEXT, hg);
    }
    CloseClipboard();
}

void rebuildViewItems() {
    const auto sorted = g.inv.getSortedItems(g.sortField, g.sortAsc);
    const std::string q = lowerA(U(trimW(g.search)));
    g.viewItems.clear();
    for (const auto& it : sorted) {
        const bool isOut = it.quantity == 0, isLow = g.inv.isItemLowStock(it);
        if (g.page == Page::Inventory) {
            if (g.stockFilter == StockFilter::InStock && (isOut || isLow)) continue;
            if (g.stockFilter == StockFilter::LowStock && !isLow) continue;
            if (g.stockFilter == StockFilter::OutOfStock && !isOut) continue;
            if (g.stockFilter == StockFilter::Expiring && Inventory::daysUntilExpiry(it.expiryDate) > 30) continue;
            if (!g.catFilter.empty() && it.category != g.catFilter) continue;
            if (g.supFilterId > 0 && it.supplierId != g.supFilterId) continue;
        }
        if (!q.empty()) {
            const std::string sup = lowerA(g.inv.getSupplierName(it.supplierId));
            if (std::to_string(it.itemCode).find(q) == std::string::npos &&
                lowerA(it.sku).find(q) == std::string::npos &&
                lowerA(it.itemName).find(q) == std::string::npos &&
                lowerA(it.category).find(q) == std::string::npos &&
                lowerA(it.barcode).find(q) == std::string::npos &&
                lowerA(it.batchNumber).find(q) == std::string::npos &&
                sup.find(q) == std::string::npos) continue;
        }
        g.viewItems.push_back(it);
    }
    const int maxPg = std::max(0, static_cast<int>((g.viewItems.size() + kPageSize - 1) / kPageSize) - 1);
    g.invPage = std::clamp(g.invPage, 0, maxPg);
}

void syncChildVisibility() {
    auto sw = [](HWND h, bool show) { if (h) ShowWindow(h, show ? SW_SHOW : SW_HIDE); };
    sw(g.hLogUser, !g.loggedIn);
    sw(g.hLogPass, !g.loggedIn);
    sw(g.hSearch, g.loggedIn);

    const bool showPos = g.loggedIn && g.page == Page::POS && g.posTab == 0;
    sw(g.hPosDisc, showPos);
    sw(g.hPosTender, showPos);
    sw(g.hPosCust, showPos);
    if (showPos && g.hPosCust) {
        const int prevSel = static_cast<int>(SendMessageW(g.hPosCust, CB_GETCURSEL, 0, 0));
        SendMessageW(g.hPosCust, CB_RESETCONTENT, 0, 0);
        g.posCustIds.clear();
        g.posCustIds.push_back(0);
        SendMessageW(g.hPosCust, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Walk-in Customer"));
        for (const auto& c : g.inv.getCustomers()) {
            if (c.isArchived) continue;
            g.posCustIds.push_back(c.id);
            const std::wstring lbl = W(c.name) + (c.debtCents > 0 ? (L" (Due " + money(c.debtCents) + L")") : L"");
            SendMessageW(g.hPosCust, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(lbl.c_str()));
        }
        SendMessageW(g.hPosCust, CB_SETCURSEL, std::clamp(prevSel, 0, static_cast<int>(g.posCustIds.size()) - 1), 0);
    }

    const bool showSet = g.loggedIn && g.page == Page::Admin && g.adminTab == 0;
    sw(g.hSetBiz, showSet); sw(g.hSetAddr, showSet); sw(g.hSetPhone, showSet); sw(g.hSetCur, showSet);
    sw(g.hSetTax, showSet); sw(g.hSetMin, showSet); sw(g.hSetReord, showSet); sw(g.hSetFixed, showSet);
    if (showSet && g.hSetBiz) {
        const auto& s = g.inv.getSettings();
        SetWindowTextW(g.hSetBiz, W(s.businessName).c_str());
        SetWindowTextW(g.hSetAddr, W(s.businessAddress).c_str());
        SetWindowTextW(g.hSetPhone, W(s.businessPhone).c_str());
        SetWindowTextW(g.hSetCur, W(s.currency).c_str());
        SetWindowTextW(g.hSetTax, fmtD(s.taxRatePct).c_str());
        SetWindowTextW(g.hSetMin, std::to_wstring(s.defaultMinStock).c_str());
        SetWindowTextW(g.hSetReord, std::to_wstring(s.defaultReorderTarget).c_str());
        SetWindowTextW(g.hSetFixed, W(MoneyCents::formatPlain(s.monthlyFixedCostCents)).c_str());
    }
}

std::string getExecutableDir() {
    wchar_t buf[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return ".";
    return fs::path(buf).parent_path().string();
}

void initDataDirectories() {
    g.appDir = getExecutableDir();
    const fs::path exeDir(g.appDir);
    g.portableMode = fs::exists(exeDir / "portable.flag") || fs::exists(exeDir / ".portable");

    if (g.portableMode) {
        g.dataDir = (exeDir / "data").string();
    } else {
        // Store user data outside Program Files so upgrades/uninstalls never erase records
        const char* localApp = std::getenv("LOCALAPPDATA");
        const char* roamApp = std::getenv("APPDATA");
        if (localApp && localApp[0] != '\0') {
            g.dataDir = (fs::path(localApp) / "InventoStore").string();
        } else if (roamApp && roamApp[0] != '\0') {
            g.dataDir = (fs::path(roamApp) / "InventoStore").string();
        } else {
            g.dataDir = (exeDir / "data").string();
        }
    }

    g.backupsDir = (fs::path(g.dataDir) / "backups").string();
    g.reportsDir = (fs::path(g.dataDir) / "reports").string();
    g.dataFile = (fs::path(g.dataDir) / "inventory.dat").string();

    std::error_code ec;
    fs::create_directories(g.dataDir, ec);
    fs::create_directories(g.backupsDir, ec);
    fs::create_directories(g.reportsDir, ec);

    // Seed default-settings.dat on brand-new install (never overwrites user settings)
    const fs::path targetSettings = fs::path(g.dataDir) / "settings.dat";
    const fs::path seedSettings = exeDir / "default-settings.dat";
    if (!fs::exists(targetSettings) && fs::exists(seedSettings)) {
        fs::copy_file(seedSettings, targetSettings, fs::copy_options::skip_existing, ec);
    }

    // One-time safe migration if user has legacy data sitting beside the exe
    const fs::path targetInv = fs::path(g.dataFile);
    const fs::path legacyInv = exeDir / "inventory.dat";
    if (!g.portableMode && !fs::exists(targetInv) && fs::exists(legacyInv)) {
        const char* legacyFiles[] = {
            "inventory.dat", "suppliers.dat", "purchase_orders.dat", "transactions.dat",
            "customers.dat", "credit_ledger.dat", "sales.dat", "expenses.dat",
            "registers.dat", "users.dat", "audit.dat", "settings.dat"
        };
        for (const char* f : legacyFiles) {
            const fs::path src = exeDir / f;
            const fs::path dst = fs::path(g.dataDir) / f;
            if (fs::exists(src) && !fs::exists(dst)) {
                fs::copy_file(src, dst, fs::copy_options::skip_existing, ec);
            }
        }
    }
}

void maybePreUpgradeBackup() {
    const fs::path verFile = fs::path(g.dataDir) / "last_version.txt";
    std::string prevVer;
    if (fs::exists(verFile)) {
        std::ifstream in(verFile);
        std::getline(in, prevVer);
    }
    const std::string curVer(APP_VERSION);
    if (prevVer != curVer && fs::exists(g.dataFile)) {
        std::string bkFolder, bkErr;
        g.inv.createBackup(g.backupsDir, bkFolder, bkErr, 15);
    }
    std::string err;
    SecurityUtil::writeFileAtomic(verFile.string(), curVer + "\n", err);
}

void refresh() {
    rebuildViewItems();
    if (g.hwnd) {
        std::wstring t = W(g.inv.getSettings().businessName) + L" v" + W(APP_VERSION) +
                         (g.portableMode ? L" (Portable)" : L" \u2022 Inventory & POS Suite");
        if (const UserAccount* u = g.inv.getCurrentUser()) t += L" [" + W(u->username) + L" \u2022 " + W(Inventory::roleLabel(u->role)) + L"]";
        if (g.isDirty) t += L" *";
        SetWindowTextW(g.hwnd, t.c_str());
        InvalidateRect(g.hwnd, nullptr, FALSE);
    }
}

void persistChange(const std::wstring& msg, ToastKind k = ToastKind::Success) {
    g.isDirty = true;
    if (g.inv.getSettings().autoSave) {
        std::string err;
        if (g.inv.saveAllData(g.dataFile, err)) g.isDirty = false;
        else { toast(L"Save failed: " + W(err), ToastKind::Error); refresh(); return; }
    }
    toast(msg, k);
    refresh();
}

void goPage(Page p) {
    g.page = p; g.scrollY = 0.0f; g.showNotif = false;
    syncChildVisibility(); refresh();
}

// --- GDI+ Primitives ---
void rrPath(GraphicsPath& p, const RectF& r, float rad) {
    const float rr = std::min(std::min(r.Width, r.Height) * 0.5f, std::max(0.0f, rad));
    const float d = rr * 2.0f;
    if (rr <= 0.1f) { p.AddRectangle(r); return; }
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}
void fillRR(Graphics& g2, const RectF& r, float rad, const Color& c) { GraphicsPath p; rrPath(p, r, rad); SolidBrush b(c); g2.FillPath(&b, &p); }
void strokeRR(Graphics& g2, const RectF& r, float rad, const Color& c, float w = 1.0f) { GraphicsPath p; rrPath(p, r, rad); Pen pn(c, w); g2.DrawPath(&pn, &p); }
void card(Graphics& g2, const RectF& r, float rad = 11.0f) {
    fillRR(g2, RectF(r.X, r.Y + S(2), r.Width, r.Height), rad, Color(14, 15, 23, 42));
    fillRR(g2, r, rad, kCard);
    strokeRR(g2, r, rad, kBorder, 1.0f);
}
void txt(Graphics& g2, const std::wstring& s, const Font& f, const Color& c, const RectF& r,
         Gdiplus::StringAlignment ha = StringAlignmentNear, Gdiplus::StringAlignment va = StringAlignmentCenter, bool ell = true) {
    SolidBrush b(c); StringFormat sf; sf.SetAlignment(ha); sf.SetLineAlignment(va); sf.SetFormatFlags(StringFormatFlagsNoWrap);
    if (ell) sf.SetTrimming(StringTrimmingEllipsisCharacter);
    g2.DrawString(s.c_str(), -1, &f, r, &sf, &b);
}
void badge(Graphics& g2, const RectF& r, const std::wstring& s, const Color& bg, const Color& fg, const Font& f) {
    fillRR(g2, r, r.Height * 0.5f, bg); txt(g2, s, f, fg, r, StringAlignmentCenter, StringAlignmentCenter, false);
}
void addHit(const RectF& r, HitKind k, int p = 0) { g.hits.push_back({r, k, p}); }
bool hov(int idx) { return idx == g.hoverIdx; }
int findHit(float x, float y) {
    for (int i = static_cast<int>(g.hits.size()) - 1; i >= 0; --i) {
        const auto& r = g.hits[static_cast<std::size_t>(i)].rect;
        if (x >= r.X && x <= r.X + r.Width && y >= r.Y && y <= r.Y + r.Height) return i;
    }
    return -1;
}
int btn(Graphics& g2, const RectF& r, const std::wstring& lbl, const Font& f, HitKind k, int param, bool primary = false, bool danger = false) {
    const int i = static_cast<int>(g.hits.size()); addHit(r, k, param);
    Color bg = kCard, fg = kTextMain;
    if (primary) { bg = hov(i) ? kPrimaryHov : kPrimary; fg = Color(255, 255, 255, 255); }
    else if (danger) { bg = hov(i) ? kDanger : kDangerSoft; fg = hov(i) ? Color(255, 255, 255, 255) : kDanger; }
    else if (hov(i)) bg = kNeutralSoft;
    fillRR(g2, r, S(7), bg);
    if (!primary && !danger) strokeRR(g2, r, S(7), kBorder, 1.0f);
    txt(g2, lbl, f, fg, r, StringAlignmentCenter);
    return i;
}

void drawBrandIcon(Graphics& g2, float x, float y, float sz) {
    fillRR(g2, RectF(x, y, sz, sz), sz * 0.28f, kPrimary);
    const float cx = x + sz * 0.5f, cy = y + sz * 0.5f, d = sz * 0.26f;
    Pen p(Color(255, 255, 255, 255), S(1.8f));
    p.SetLineJoin(LineJoinRound);
    PointF hex[6] = {{cx, cy-d},{cx+d*0.9f,cy-d*0.45f},{cx+d*0.9f,cy+d*0.45f},{cx,cy+d},{cx-d*0.9f,cy+d*0.45f},{cx-d*0.9f,cy-d*0.45f}};
    g2.DrawPolygon(&p, hex, 6);
    g2.DrawLine(&p, cx, cy, cx, cy+d);
    g2.DrawLine(&p, cx, cy, cx+d*0.9f, cy-d*0.45f);
    g2.DrawLine(&p, cx, cy, cx-d*0.9f, cy-d*0.45f);
}

// --- Simple Generic Form Modal Helper (for clean, concise ERP dialogs) ---
struct FieldSpec {
    std::wstring label;
    std::wstring value;
    bool numeric = false;
    bool readOnly = false;
    bool isPassword = false;
};

struct FormDlgData {
    std::wstring title;
    std::wstring subtitle;
    std::wstring okLabel = L"Save";
    std::vector<FieldSpec> fields;
    std::vector<HWND> edits;
    std::wstring error;
    bool accepted = false;
    bool done = false;
};

void centerOver(HWND c, HWND p) {
    RECT rp{}, rc{}; GetWindowRect(p, &rp); GetWindowRect(c, &rc);
    SetWindowPos(c, nullptr, std::max(0L, rp.left + ((rp.right - rp.left) - (rc.right - rc.left)) / 2),
                 std::max(0L, rp.top + ((rp.bottom - rp.top) - (rc.bottom - rc.top)) / 2), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void drawOwnerBtn(LPDRAWITEMSTRUCT dis, bool primary) {
    Graphics g2(dis->hDC); g2.SetSmoothingMode(SmoothingModeAntiAlias); g2.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    RectF r(0, 0, static_cast<float>(dis->rcItem.right - dis->rcItem.left), static_cast<float>(dis->rcItem.bottom - dis->rcItem.top));
    SolidBrush clr(kCard); g2.FillRectangle(&clr, r);
    const bool pr = (dis->itemState & ODS_SELECTED) != 0;
    RectF b(1, 1, r.Width - 2, r.Height - 2);
    fillRR(g2, b, S(8), primary ? (pr ? kPrimaryHov : kPrimary) : (pr ? kBorder : kNeutralSoft));
    if (!primary) strokeRR(g2, b, S(8), kBorder, 1.0f);
    wchar_t lb[64]{}; GetWindowTextW(dis->hwndItem, lb, 64);
    FontFamily fam(L"Segoe UI"); Font f(&fam, S(12.5f), FontStyleBold, UnitPixel);
    txt(g2, lb, f, primary ? Color(255, 255, 255, 255) : kTextMain, b, StringAlignmentCenter);
}

LRESULT CALLBACK GenericFormProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* d = reinterpret_cast<FormDlgData*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            d = static_cast<FormDlgData*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
            const int p = SI(24), w = SI(404);
            int y = SI(98);
            for (std::size_t i = 0; i < d->fields.size(); ++i) {
                const auto& fs = d->fields[i];
                DWORD st = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
                if (fs.numeric) st |= ES_NUMBER;
                if (fs.readOnly) st |= ES_READONLY;
                if (fs.isPassword) st |= ES_PASSWORD;
                HWND h = CreateWindowExW(0, L"EDIT", fs.value.c_str(), st, p + SI(10), y, w - SI(20), SI(22),
                                         hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(3000 + i)), nullptr, nullptr);
                SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g.hFontIn), TRUE);
                d->edits.push_back(h);
                y += SI(56);
            }
            const int by = y + SI(8);
            CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                            p + w - SI(226), by, SI(100), SI(36), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), nullptr, nullptr);
            CreateWindowExW(0, L"BUTTON", d->okLabel.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON,
                            p + w - SI(118), by, SI(118), SI(36), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), nullptr, nullptr);
            if (!d->edits.empty()) SetFocus(d->edits[d->fields[0].readOnly && d->edits.size() > 1 ? 1 : 0]);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{}; HDC hdc = BeginPaint(hwnd, &ps); RECT rc{}; GetClientRect(hwnd, &rc);
            Graphics g2(hdc); g2.SetSmoothingMode(SmoothingModeAntiAlias); g2.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
            SolidBrush bg(kCard); g2.FillRectangle(&bg, 0, 0, rc.right, rc.bottom);
            SolidBrush ac(kPrimary); g2.FillRectangle(&ac, 0.0f, 0.0f, static_cast<float>(rc.right), S(4));
            FontFamily fam(L"Segoe UI");
            Font fT(&fam, S(18.5f), FontStyleBold, UnitPixel);
            Font fS(&fam, S(11.8f), FontStyleRegular, UnitPixel);
            Font fL(&fam, S(10.8f), FontStyleBold, UnitPixel);
            if (d) {
                const float p = S(24), w = S(404);
                txt(g2, d->title, fT, kTextMain, RectF(p, S(16), w, S(26)));
                txt(g2, d->subtitle, fS, kTextMuted, RectF(p, S(42), w, S(18)));
                float y = S(92);
                for (const auto& fs : d->fields) {
                    txt(g2, fs.label, fL, kTextMuted, RectF(p, y - S(18), w, S(16)));
                    fillRR(g2, RectF(p, y, w, S(34)), S(7), fs.readOnly ? kNeutralSoft : kCard);
                    strokeRR(g2, RectF(p, y, w, S(34)), S(7), kBorder, 1.1f);
                    y += S(56);
                }
            }
            EndPaint(hwnd, &ps); return 0;
        }
        case WM_DRAWITEM: drawOwnerBtn(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), reinterpret_cast<LPDRAWITEMSTRUCT>(lp)->CtlID == IDOK); return TRUE;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetBkColor(hdc, kRefWhite); SetTextColor(hdc, kRefText);
            return reinterpret_cast<LRESULT>(g.hBrWhite);
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDOK && d) {
                for (std::size_t i = 0; i < d->fields.size(); ++i) d->fields[i].value = getTxt(d->edits[i]);
                d->accepted = true; d->done = true; DestroyWindow(hwnd); return 0;
            }
            if (LOWORD(wp) == IDCANCEL && d) { d->done = true; DestroyWindow(hwnd); return 0; }
            break;
        case WM_CLOSE: if (d) d->done = true; DestroyWindow(hwnd); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool runFormModal(FormDlgData& d) {
    const int clientH = SI(166 + static_cast<int>(d.fields.size()) * 56);
    RECT rc{0, 0, SI(452), clientH};
    AdjustWindowRectEx(&rc, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME, kDlgCls, d.title.c_str(),
                                WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                                g.hwnd, nullptr, GetModuleHandleW(nullptr), &d);
    if (!hDlg) return false;
    EnableWindow(g.hwnd, FALSE); centerOver(hDlg, g.hwnd); ShowWindow(hDlg, SW_SHOW);
    MSG msg{};
    while (!d.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hDlg, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    EnableWindow(g.hwnd, TRUE); SetActiveWindow(g.hwnd);
    return d.accepted;
}

// --- Workflow Actions ---
void openReportFile(const std::string& path, bool ok, const std::string& err, const std::wstring& msg) {
    if (!ok) { MessageBoxW(g.hwnd, W(err).c_str(), L"Report Error", MB_OK | MB_ICONERROR); return; }
    ShellExecuteW(g.hwnd, L"open", W(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    toast(msg, ToastKind::Info);
}

void doReceipt(int saleId, int widthMm) {
    const Sale* s = g.inv.findSaleById(saleId); if (!s) return;
    std::string err; const std::string path = (fs::path(g.reportsDir) / ("receipt_" + s->invoiceNumber + ".html")).string();
    openReportFile(path, ReportsAndBarcode::generateThermalReceiptHtml(g.inv, *s, widthMm, path, err), err,
                   L"Opened " + std::to_wstring(widthMm) + L"mm receipt (Ctrl+P)");
}
void doInvoice(int saleId) {
    const Sale* s = g.inv.findSaleById(saleId); if (!s) return;
    std::string err; const std::string path = (fs::path(g.reportsDir) / ("invoice_" + s->invoiceNumber + ".html")).string();
    openReportFile(path, ReportsAndBarcode::generateInvoiceHtml(g.inv, *s, path, err), err, L"Opened invoice (Ctrl+P -> PDF)");
}

void doBackup() {
    std::string folder, err;
    if (!g.inv.createBackup(g.backupsDir, folder, err, 15)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Backup Error", MB_OK | MB_ICONERROR); return;
    }
    const auto p = folder.find_last_of("\\/");
    toast(L"Backup saved: " + W(p == std::string::npos ? folder : folder.substr(p + 1)));
}

void doRestore() {
    BROWSEINFOW bi{}; bi.hwndOwner = g.hwnd; bi.lpszTitle = L"Select backup folder containing inventory.dat";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi); if (!pidl) return;
    wchar_t buf[MAX_PATH]{}; const bool ok = SHGetPathFromIDListW(pidl, buf) != 0; CoTaskMemFree(pidl);
    if (!ok) return;
    std::string err;
    if (!g.inv.validateBackupFolder(U(buf), err)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Invalid Backup", MB_OK | MB_ICONERROR); return;
    }
    if (MessageBoxW(g.hwnd, L"Validated backup found. Replace current data with this backup?",
                    L"Confirm Restore", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (!g.inv.restoreBackup(U(buf), g.dataFile, err)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Restore Error", MB_OK | MB_ICONERROR); return;
    }
    g.isDirty = false; syncChildVisibility(); toast(L"Backup restored cleanly!"); refresh();
}

void doLoadDemoSuite() {
    std::string err; int s1=0, s2=0, s3=0;
    if (g.inv.getSuppliers().empty()) {
        g.inv.addSupplier({0, "EthioTech Wholesale", "Dawit Bekele", "+251-911-234567", "sales@ethiotech.example", "Bole, Addis Ababa", "Merkato"}, s1, err);
        g.inv.addSupplier({0, "Habesha Electronics", "Sara Tesfaye", "+251-912-876543", "orders@habesha.example", "Merkato, Addis Ababa", "Dire Dawa"}, s2, err);
        g.inv.addSupplier({0, "Addis Office Supply", "Yonas Alemu", "+251-913-445566", "info@addisoffice.example", "Kazanchis, Addis Ababa", "Harar"}, s3, err);
    } else {
        s1 = g.inv.getSuppliers()[0].id; s2 = g.inv.getSuppliers().size()>1 ? g.inv.getSuppliers()[1].id : s1; s3 = g.inv.getSuppliers().size()>2 ? g.inv.getSuppliers()[2].id : s1;
    }
    const std::vector<InventoryItem> items = {
        {101, "Laptop Pro 15",       12, 85000, "TECH-101", "Computers",   "15-inch i7 laptop",       "pcs",  68000, s1, 5, "INV00101", "",           "Warehouse A", "B27-01", {{"Warehouse A",8},{"Main Store",4}}},
        {102, "Mechanical Keyboard", 24,  4800, "PER-102",  "Peripherals", "RGB mechanical keyboard", "pcs",   3100, s2, 6, "INV00102", "",           "Main Store",  "B27-02", {{"Main Store",24}}},
        {103, "Wireless Mouse",       4,  1850, "PER-103",  "Peripherals", "2.4GHz ergonomic mouse",  "pcs",   1100, s2, 8, "INV00103", "",           "Main Store",  "B27-03", {{"Main Store",4}}},
        {104, "27-inch 4K Monitor",   0, 29500, "MON-104",  "Displays",    "IPS 4K monitor",          "pcs",  22800, s1, 4, "INV00104", "",           "Warehouse A", "B27-04", {{"Warehouse A",0}}},
        {105, "USB-C Docking Hub",    8,  4200, "ACC-105",  "Accessories", "7-in-1 HDMI/USB/PD hub",  "pcs",   2700, s2, 5, "INV00105", "",           "Main Store",  "B27-05", {{"Main Store",8}}},
        {106, "NVMe SSD 1TB",         2,  7900, "STR-106",  "Storage",     "PCIe Gen4 SSD",           "pcs",   5600, s1, 5, "INV00106", "",           "Warehouse B", "B27-06", {{"Warehouse B",2}}},
        {107, "Thermal Paper Roll",  15,   320, "SUP-107",  "Consumables", "80mm receipt rolls",      "pack",   190, s3, 6, "INV00107", "2027-01-18", "Main Store",  "B27-07", {{"Main Store",15}}},
        {108, "Noise-Cancel Headset", 3,  9600, "AUD-108",  "Audio",       "Bluetooth ANC headset",   "pcs",   6400, s2, 5, "INV00108", "",           "Main Store",  "B27-08", {{"Main Store",3}}}
    };
    int added = 0; for (const auto& it : items) if (g.inv.addItem(it, err)) added++;
    if (g.inv.getCustomers().empty()) {
        int c1=0, c2=0;
        g.inv.addCustomer({0, "Ahmed Mohammed", "+251-911-551122", "Bole Sub-City", "Regular wholesale buyer"}, c1, err);
        g.inv.addCustomer({0, "Beka Tadesse", "+251-912-667788", "Piassa", "Credit customer"}, c2, err);
        g.inv.recordCustomerCredit(c1, MoneyCents::fromDouble(12500), "2026-12-20", "Opening balance", err);
    }
    if (g.inv.getPurchaseOrders().empty()) {
        int poId = 0;
        g.inv.createPurchaseOrder(s1, {{104,"27-inch 4K Monitor",6,0,22800},{106,"NVMe SSD 1TB",10,0,5600}}, "Q1 restock", poId, err);
    }
    if (!g.inv.getOpenRegister()) g.inv.openCashRegister(MoneyCents::fromDouble(5000), "Morning drawer", err);
    if (g.inv.getSales().empty()) {
        Sale demoSale;
        g.inv.completeSale({{102,"Mechanical Keyboard","pcs",2,MoneyCents::fromDouble(4800),0,false}},
                           0, PaymentMethod::Telebirr, 0, false, 0, "Demo checkout", demoSale, err);
        g.lastSaleId = demoSale.id;
    }
    if (g.inv.getExpenses().empty()) {
        g.inv.addExpense(ExpenseCategory::Transport, MoneyCents::fromDouble(850), "Cash", "Delivery taxi", err);
    }
    persistChange(L"Loaded demo suite (" + std::to_wstring(added) + L" products, customers, PO & sale)");
}

void doAddOrEditProduct(bool isEdit, int code = 0) {
    InventoryItem it{};
    if (isEdit) {
        const InventoryItem* ex = g.inv.findByCode(code); if (!ex) return; it = *ex;
    } else {
        it.minStockLevel = g.inv.getSettings().defaultMinStock;
    }
    FormDlgData d;
    d.title = isEdit ? L"Edit Product" : L"Add New Product";
    d.subtitle = L"SKU, category, cost/selling price, batch, expiry & location";
    d.okLabel = isEdit ? L"Save Product" : L"Add Product";
    d.fields = {
        {L"ITEM CODE *", isEdit ? std::to_wstring(it.itemCode) : L"", true, isEdit, false},
        {L"PRODUCT NAME *", W(it.itemName), false, false, false},
        {L"SKU (AUTO IF BLANK)", W(it.sku), false, false, false},
        {L"CATEGORY", W(it.category), false, false, false},
        {L"UNIT (pcs/kg/box/pack)", W(it.unit), false, false, false},
        {L"COST PRICE", fmtD(it.costPrice), false, false, false},
        {L"SELLING PRICE *", fmtD(it.price), false, false, false},
        {L"QUANTITY *", std::to_wstring(it.quantity), true, false, false},
        {L"MIN STOCK / BATCH (e.g. 5|B27)", std::to_wstring(it.minStockLevel) + L"|" + W(it.batchNumber), false, false, false},
        {L"EXPIRY (YYYY-MM-DD) | LOCATION", W(it.expiryDate) + L"|" + W(it.location), false, false, false}
    };
    if (!runFormModal(d)) return;
    if (!isEdit) parseInt(d.fields[0].value, it.itemCode);
    it.itemName = U(d.fields[1].value);
    it.sku = U(d.fields[2].value);
    it.category = U(d.fields[3].value);
    it.unit = U(d.fields[4].value);
    parseDbl(d.fields[5].value, it.costPrice);
    parseDbl(d.fields[6].value, it.price);
    parseInt(d.fields[7].value, it.quantity);
    {
        const auto mb = d.fields[8].value;
        const auto bar = mb.find(L'|');
        parseInt(bar == std::wstring::npos ? mb : mb.substr(0, bar), it.minStockLevel);
        if (bar != std::wstring::npos) it.batchNumber = U(mb.substr(bar + 1));
    }
    {
        const auto el = d.fields[9].value;
        const auto bar = el.find(L'|');
        it.expiryDate = U(bar == std::wstring::npos ? el : el.substr(0, bar));
        if (bar != std::wstring::npos) it.location = U(el.substr(bar + 1));
    }
    std::string err;
    const bool ok = isEdit ? g.inv.updateItemFull(it, err) : g.inv.addItem(it, err);
    if (!ok) { MessageBoxW(g.hwnd, W(err).c_str(), L"Product Error", MB_OK | MB_ICONERROR); return; }
    g.selectedCode = it.itemCode;
    persistChange(isEdit ? L"Product updated" : L"Product added");
}

void doStockMove(int code) {
    const InventoryItem* ex = g.inv.findByCode(code); if (!ex) return;
    FormDlgData d;
    d.title = L"Stock Movement \u2022 " + W(ex->itemName);
    d.subtitle = L"Type: 1=Receive(+) 2=Sale(-) 3=Damaged(-) 4=Return(+) 5=Adjust(+/-)";
    d.okLabel = L"Record";
    d.fields = {
        {L"TYPE (1-5)", L"1", true, false, false},
        {L"QUANTITY", L"1", false, false, false},
        {L"NOTE / REFERENCE", L"", false, false, false}
    };
    if (!runFormModal(d)) return;
    int t = 1, q = 0; parseInt(d.fields[0].value, t); parseInt(d.fields[1].value, q);
    StockMoveType mt = StockMoveType::Receive;
    if (t == 2) mt = StockMoveType::Sale;
    else if (t == 3) mt = StockMoveType::Damaged;
    else if (t == 4) mt = StockMoveType::Returned;
    else if (t == 5) mt = StockMoveType::Adjustment;
    std::string err;
    if (!g.inv.recordStockMovement(code, mt, q, U(d.fields[2].value), "", err)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Stock Error", MB_OK | MB_ICONERROR); return;
    }
    persistChange(L"Recorded " + W(Inventory::stockMoveTypeLabel(mt)));
}

void doTransferLocation(int code) {
    const InventoryItem* ex = g.inv.findByCode(code); if (!ex) return;
    std::wstring locs;
    for (std::size_t i = 0; i < ex->locationStocks.size(); ++i) {
        if (i > 0) locs += L", ";
        locs += W(ex->locationStocks[i].location) + L":" + std::to_wstring(ex->locationStocks[i].quantity);
    }
    FormDlgData d;
    d.title = L"Multi-Location Transfer";
    d.subtitle = locs.empty() ? W(ex->location) : locs;
    d.okLabel = L"Transfer";
    d.fields = {
        {L"FROM LOCATION", W(ex->locationStocks.empty() ? ex->location : ex->locationStocks[0].location)},
        {L"TO LOCATION", L"Main Store"},
        {L"QUANTITY", L"1", true},
        {L"NOTE", L""}
    };
    if (!runFormModal(d)) return;
    int q = 0; parseInt(d.fields[2].value, q);
    std::string err;
    if (!g.inv.transferStockBetweenLocations(code, U(d.fields[0].value), U(d.fields[1].value), q, U(d.fields[3].value), err)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Transfer Error", MB_OK | MB_ICONERROR); return;
    }
    persistChange(L"Transferred stock between locations");
}

void doReturnToSupplier(int code) {
    const InventoryItem* ex = g.inv.findByCode(code); if (!ex) return;
    FormDlgData d;
    d.title = L"Return to Supplier";
    d.subtitle = W(ex->itemName) + L" (Avail: " + std::to_wstring(ex->quantity) + L")";
    d.okLabel = L"Return";
    d.fields = {{L"QUANTITY", L"1", true}, {L"REASON", L"Defective / wrong item"}};
    if (!runFormModal(d)) return;
    int q = 0; parseInt(d.fields[0].value, q);
    std::string err;
    if (!g.inv.returnToSupplier(code, q, U(d.fields[1].value), err)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Return Error", MB_OK | MB_ICONERROR); return;
    }
    persistChange(L"Returned stock to supplier", ToastKind::Warning);
}

void doStockCountPrompt() {
    if (g.inv.isEmpty()) return;
    const auto it = g.inv.findByCode(g.selectedCode > 0 ? g.selectedCode : g.inv.getAllItems()[0].itemCode);
    if (!it) return;
    FormDlgData d;
    d.title = L"Physical Stock Count";
    d.subtitle = W(it->sku) + L" \u2022 " + W(it->itemName) + L" (System: " + std::to_wstring(it->quantity) + L")";
    d.okLabel = L"Apply Count";
    d.fields = {{L"COUNTED QUANTITY", std::to_wstring(it->quantity), true}, {L"NOTE", L"Shelf verification"}};
    if (!runFormModal(d)) return;
    int counted = 0; parseInt(d.fields[0].value, counted);
    const auto disc = g.inv.computeDiscrepancies({{it->itemCode, counted}});
    if (disc.empty()) { toast(L"No discrepancy — stock matches!", ToastKind::Info); return; }
    std::wstring prompt = L"Discrepancy detected:\nSystem: " + std::to_wstring(disc[0].systemQty) +
                          L"  |  Counted: " + std::to_wstring(disc[0].countedQty) +
                          L"\nVariance: " + (disc[0].variance >= 0 ? L"+" : L"") + std::to_wstring(disc[0].variance) +
                          L" (" + money(disc[0].costImpactCents) + L")\n\nApply stock adjustment?";
    if (MessageBoxW(g.hwnd, prompt.c_str(), L"Discrepancy Report", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    std::string err;
    if (g.inv.applyStockCount({{it->itemCode, counted}}, U(d.fields[1].value), err))
        persistChange(L"Stock count applied (" + std::to_wstring(disc[0].variance) + L")");
}

void doShowBarcode(int code) {
    const InventoryItem* ex = g.inv.findByCode(code); if (!ex) return;
    std::string err;
    if (MessageBoxW(g.hwnd, (L"Barcode (Code 39): " + W(ex->barcode) + L"\nSKU: " + W(ex->sku) +
                             L"\nPrice: " + moneyD(ex->price) + L"\n\nPrint label now?").c_str(),
                    L"Barcode Label", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        if (!ReportsAndBarcode::printBarcodeLabel(g.hwnd, *ex, g.inv.getSettings(), err) && !err.empty()) {
            MessageBoxW(g.hwnd, W(err).c_str(), L"Print Error", MB_OK | MB_ICONERROR);
        }
    }
}

void doAddCart(int code) {
    const InventoryItem* p = g.inv.findByCode(code);
    if (!p) return;
    if (p->quantity <= 0) { toast(L"Out of stock!", ToastKind::Error); return; }
    for (auto& ci : g.cart) {
        if (ci.itemCode == code) {
            if (ci.quantity >= p->quantity) { toast(L"Max available stock reached", ToastKind::Warning); return; }
            ci.quantity++;
            InvalidateRect(g.hwnd, nullptr, FALSE);
            return;
        }
    }
    g.cart.push_back({p->itemCode, p->itemName, p->unit, 1, MoneyCents::fromDouble(p->price),
                      MoneyCents::fromDouble(p->costPrice), p->costPrice > 0.0});
    InvalidateRect(g.hwnd, nullptr, FALSE);
}

void doCompleteSale() {
    if (g.cart.empty()) { toast(L"Cart is empty", ToastKind::Warning); return; }
    const MoneyCents::Cents disc = g.hPosDisc ? parseCents(getTxt(g.hPosDisc)) : 0;
    const MoneyCents::Cents tend = g.hPosTender ? parseCents(getTxt(g.hPosTender)) : 0;
    int custId = 0;
    if (g.hPosCust) {
        const int sel = static_cast<int>(SendMessageW(g.hPosCust, CB_GETCURSEL, 0, 0));
        if (sel >= 0 && static_cast<std::size_t>(sel) < g.posCustIds.size()) custId = g.posCustIds[static_cast<std::size_t>(sel)];
    }
    // Pre-credit risk warning if selling on credit to overdue/LateRisk customer
    if (g.posMethod == PaymentMethod::Credit && custId > 0) {
        if (const Customer* c = g.inv.findCustomerById(custId)) {
            if (Inventory::isCustomerOverdue(*c) || Inventory::evaluateCustomerTrust(*c) == CustomerTrust::LateRisk) {
                if (MessageBoxW(g.hwnd, (L"RISK GUARD: " + W(c->name) + L" has overdue/late-risk history (Current debt: " +
                                         money(c->debtCents) + L"). Proceed with credit sale?").c_str(),
                                L"Pre-Credit Risk Guard", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
            }
        }
    }
    Sale sale; std::string err;
    if (!g.inv.completeSale(g.cart, custId, g.posMethod, disc, g.posApplyTax, tend, "", sale, err)) {
        MessageBoxW(g.hwnd, W(err).c_str(), L"Checkout Error", MB_OK | MB_ICONERROR); return;
    }
    g.cart.clear();
    g.lastSaleId = sale.id;
    if (g.hPosDisc) SetWindowTextW(g.hPosDisc, L"0");
    if (g.hPosTender) SetWindowTextW(g.hPosTender, L"0");
    persistChange(L"Sale " + W(sale.invoiceNumber) + L" completed!" +
                  (sale.changeCents > 0 ? (L" Change: " + money(sale.changeCents)) : L""));
}

// --- Rendering ---
void renderLogin(Graphics& g2, float cw, float ch) {
    SolidBrush bg(kBgSide); g2.FillRectangle(&bg, 0.0f, 0.0f, cw, ch);
    const float cardW = S(400), cardH = S(416);
    RectF r((cw - cardW) * 0.5f, (ch - cardH) * 0.5f, cardW, cardH);
    fillRR(g2, RectF(r.X, r.Y + S(6), r.Width, r.Height), S(16), Color(80, 0, 0, 0));
    fillRR(g2, r, S(16), kCard);

    FontFamily fam(L"Segoe UI");
    Font fT(&fam, S(22), FontStyleBold, UnitPixel);
    Font fS(&fam, S(12), FontStyleRegular, UnitPixel);
    Font fL(&fam, S(11), FontStyleBold, UnitPixel);
    Font fB(&fam, S(13), FontStyleBold, UnitPixel);

    drawBrandIcon(g2, r.X + (r.Width - S(48)) * 0.5f, r.Y + S(28), S(48));
    txt(g2, W(g.inv.getSettings().businessName), fT, kTextMain, RectF(r.X + S(24), r.Y + S(88), r.Width - S(48), S(30)), StringAlignmentCenter);
    txt(g2, L"Sign in to Inventory & POS Suite", fS, kTextMuted, RectF(r.X + S(24), r.Y + S(118), r.Width - S(48), S(20)), StringAlignmentCenter);

    const float fx = r.X + S(32), fw = r.Width - S(64);
    txt(g2, L"USERNAME", fL, kTextMuted, RectF(fx, r.Y + S(156), fw, S(16)));
    strokeRR(g2, RectF(fx, r.Y + S(176), fw, S(38)), S(8), kBorder, 1.2f);
    MoveWindow(g.hLogUser, static_cast<int>(fx + S(12)), static_cast<int>(r.Y + S(185)), static_cast<int>(fw - S(24)), static_cast<int>(S(20)), TRUE);

    txt(g2, L"PASSWORD", fL, kTextMuted, RectF(fx, r.Y + S(228), fw, S(16)));
    strokeRR(g2, RectF(fx, r.Y + S(248), fw, S(38)), S(8), kBorder, 1.2f);
    MoveWindow(g.hLogPass, static_cast<int>(fx + S(12)), static_cast<int>(r.Y + S(257)), static_cast<int>(fw - S(24)), static_cast<int>(S(20)), TRUE);

    if (!g.loginError.empty()) {
        txt(g2, g.loginError, fL, kDanger, RectF(fx, r.Y + S(292), fw, S(18)), StringAlignmentCenter);
    }

    btn(g2, RectF(fx, r.Y + S(318), fw, S(42)), L"Sign In", fB, H_LOGIN_SUBMIT, 0, true);
    txt(g2, L"Default admin: admin / admin123  (Salted SHA-256)", fS, kTextMuted,
        RectF(r.X + S(20), r.Y + S(374), r.Width - S(40), S(20)), StringAlignmentCenter);
}

void renderSidebar(Graphics& g2, float sideW, float ch) {
    SolidBrush sb(kBgSide); g2.FillRectangle(&sb, 0.0f, 0.0f, sideW, ch);
    Pen edge(kSideLine, 1.0f); g2.DrawLine(&edge, sideW - 1.0f, 0.0f, sideW - 1.0f, ch);

    FontFamily fam(L"Segoe UI");
    Font fB(&fam, S(15.5f), FontStyleBold, UnitPixel);
    Font fT(&fam, S(9.5f), FontStyleRegular, UnitPixel);
    Font fN(&fam, S(12.5f), FontStyleBold, UnitPixel);
    Font fSm(&fam, S(10.8f), FontStyleRegular, UnitPixel);
    Font fCh(&fam, S(9.8f), FontStyleBold, UnitPixel);

    drawBrandIcon(g2, S(16), S(14), S(32));
    txt(g2, W(g.inv.getSettings().businessName), fB, Color(255, 255, 255, 255), RectF(S(56), S(12), sideW - S(66), S(22)));
    txt(g2, L"COMMERCIAL ERP \u2022 " + W(g.inv.getSettings().currency), fT, kSideMuted, RectF(S(56), S(34), sideW - S(66), S(14)));

    const struct { Page p; const wchar_t* l; Permission perm; } navs[] = {
        {Page::Dashboard,      L"Dashboard",       Permission::ViewDashboard},
        {Page::POS,            L"POS Checkout",    Permission::UsePOS},
        {Page::Inventory,      L"Inventory",       Permission::ViewDashboard},
        {Page::Customers,      L"Customers",       Permission::ManageCustomers},
        {Page::Suppliers,      L"Suppliers",       Permission::ManageSuppliers},
        {Page::PurchaseOrders, L"Purchase Orders", Permission::ManagePurchaseOrders},
        {Page::Finance,        L"Finance",         Permission::ManageFinance},
        {Page::Reports,        L"Reports",         Permission::ViewReports},
        {Page::Admin,          L"Admin & Data",    Permission::ViewDashboard}
    };
    const std::size_t alerts = g.inv.getLowStockCount(-1) + g.inv.getOutOfStockCount();
    float y = S(68);
    for (const auto& n : navs) {
        if (!g.inv.hasPermission(n.perm)) continue;
        RectF r(S(12), y, sideW - S(24), S(35));
        const int i = static_cast<int>(g.hits.size()); addHit(r, H_NAV_PAGE, static_cast<int>(n.p));
        const bool act = g.page == n.p;
        if (act) fillRR(g2, r, S(8), kPrimary);
        else if (hov(i)) fillRR(g2, r, S(8), kBgSideHov);
        txt(g2, n.l, fN, act ? Color(255, 255, 255, 255) : kSideText, RectF(r.X + S(14), r.Y, r.Width - S(48), r.Height));
        if (n.p == Page::Inventory && alerts > 0) {
            badge(g2, RectF(r.X + r.Width - S(30), r.Y + S(9), S(22), S(17)), std::to_wstring(alerts),
                  act ? Color(70, 255, 255, 255) : kWarning, Color(255, 255, 255, 255), fCh);
        }
        y += S(39);
    }

    // Current user + Logout + Backup card
    const float fy = ch - S(132);
    if (g.inv.hasPermission(Permission::ManageBackups)) {
        RectF bk(S(12), fy - S(40), sideW - S(24), S(32));
        const int bi = static_cast<int>(g.hits.size()); addHit(bk, H_BACKUP_QUICK);
        fillRR(g2, bk, S(8), hov(bi) ? kPrimary : kBgSideHov);
        txt(g2, L"Backup Now (Ctrl+B)", fSm, Color(255, 255, 255, 255), bk, StringAlignmentCenter);
    }
    RectF fc(S(12), fy, sideW - S(24), S(118));
    fillRR(g2, fc, S(10), kBgSideHov);
    strokeRR(g2, fc, S(10), kSideLine, 1.0f);
    if (const UserAccount* u = g.inv.getCurrentUser()) {
        txt(g2, W(u->fullName), fN, Color(255, 255, 255, 255), RectF(fc.X + S(12), fc.Y + S(10), fc.Width - S(24), S(18)));
        txt(g2, W(Inventory::roleLabel(u->role)) + L" \u2022 " + (g.isDirty ? L"Unsaved*" : L"Saved"), fSm,
            g.isDirty ? Color(255, 251, 191, 36) : kSideMuted, RectF(fc.X + S(12), fc.Y + S(29), fc.Width - S(24), S(16)));
    }
    RectF tog(fc.X + S(12), fc.Y + S(52), fc.Width - S(24), S(22)); addHit(tog, H_AUTOSAVE);
    txt(g2, L"Auto-Save", fSm, kSideText, RectF(tog.X, tog.Y, S(80), tog.Height));
    const bool as = g.inv.getSettings().autoSave;
    RectF tr(tog.X + tog.Width - S(34), tog.Y + S(3), S(32), S(16));
    fillRR(g2, tr, S(8), as ? kSuccess : Color(255, 71, 85, 105));
    SolidBrush kn(Color(255, 255, 255, 255)); g2.FillEllipse(&kn, as ? tr.X + S(18) : tr.X + S(2), tr.Y + S(2), S(12), S(12));

    RectF lo(fc.X + S(12), fc.Y + S(82), fc.Width - S(24), S(26));
    const int li = static_cast<int>(g.hits.size()); addHit(lo, H_LOGOUT);
    fillRR(g2, lo, S(7), hov(li) ? kDanger : Color(255, 44, 54, 72));
    txt(g2, L"Sign Out", fSm, Color(255, 255, 255, 255), lo, StringAlignmentCenter);
}

void renderTopBar(Graphics& g2, float sideW, float cw, float topH) {
    SolidBrush bg(kCard); g2.FillRectangle(&bg, sideW, 0.0f, cw - sideW, topH);
    Pen edge(kBorder, 1.0f); g2.DrawLine(&edge, sideW, topH - 1.0f, cw, topH - 1.0f);
    FontFamily fam(L"Segoe UI");
    Font fT(&fam, S(19), FontStyleBold, UnitPixel);
    Font fB(&fam, S(12), FontStyleBold, UnitPixel);
    Font fCh(&fam, S(9.5f), FontStyleBold, UnitPixel);

    const wchar_t* titles[] = {L"Dashboard", L"POS Checkout", L"Inventory", L"Customers & Credit", L"Suppliers", L"Purchase Orders", L"Finance & Register", L"Reports & Alerts", L"Admin & Data"};
    txt(g2, titles[static_cast<int>(g.page)], fT, kTextMain, RectF(sideW + S(20), S(14), S(260), S(34)));

    const float by = S(13), bh = S(36);
    btn(g2, RectF(cw - S(20) - S(124), by, S(124), bh), L"+ Add Product", fB, H_TOP_ADD, 0, true);

    RectF bell(cw - S(20) - S(124) - S(46), by, S(36), bh);
    const int bi = static_cast<int>(g.hits.size()); addHit(bell, H_BELL);
    fillRR(g2, bell, S(9), hov(bi) ? kNeutralSoft : kBgApp); strokeRR(g2, bell, S(9), kBorder, 1.0f);
    txt(g2, L"\u26A0", fB, kTextMain, bell, StringAlignmentCenter);
    const std::size_t nAlert = g.inv.getLowStockCount(-1) + g.inv.getOutOfStockCount() + g.inv.getExpiringItems(30).size() + g.inv.getOverdueCustomerCount();
    if (nAlert > 0) badge(g2, RectF(bell.X + S(20), bell.Y - S(2), S(19), S(16)), nAlert > 9 ? L"9+" : std::to_wstring(nAlert), kDanger, Color(255, 255, 255, 255), fCh);

    const float sr = bell.X - S(12), sw = std::max(S(180), std::min(S(320), sr - (sideW + S(250))));
    RectF sRc(sr - sw, by, sw, bh);
    fillRR(g2, sRc, S(9), kBgApp); strokeRR(g2, sRc, S(9), kBorder, 1.0f);
    MoveWindow(g.hSearch, static_cast<int>(sRc.X + S(12)), static_cast<int>(sRc.Y + S(8)), static_cast<int>(sRc.Width - S(40)), static_cast<int>(S(20)), TRUE);
    if (!g.search.empty()) {
        RectF cl(sRc.X + sRc.Width - S(26), sRc.Y + S(8), S(20), S(20)); addHit(cl, H_SEARCH_CLEAR);
        fillRR(g2, cl, S(10), kBorder); txt(g2, L"\u00D7", fB, kTextMuted, cl, StringAlignmentCenter);
    }
}

void kpi(Graphics& g2, const RectF& r, const std::wstring& lbl, const std::wstring& val, const std::wstring& sub, const Color& acc) {
    card(g2, r, S(11));
    FontFamily fam(L"Segoe UI");
    Font fL(&fam, S(10.8f), FontStyleBold, UnitPixel);
    Font fV(&fam, S(18.5f), FontStyleBold, UnitPixel);
    Font fS(&fam, S(11), FontStyleRegular, UnitPixel);
    txt(g2, lbl, fL, kTextMuted, RectF(r.X + S(16), r.Y + S(14), r.Width - S(32), S(16)));
    txt(g2, val, fV, kTextMain, RectF(r.X + S(16), r.Y + S(36), r.Width - S(32), S(30)));
    txt(g2, sub, fS, acc, RectF(r.X + S(16), r.Y + S(70), r.Width - S(32), S(16)));
}

void renderDashboard(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI");
    Font fT(&fam, S(14.5f), FontStyleBold, UnitPixel);
    Font fS(&fam, S(11.5f), FontStyleRegular, UnitPixel);
    Font fB(&fam, S(12), FontStyleBold, UnitPixel);
    const float gap = S(14), kh = S(98), kw = (w - gap * 3) / 4;
    const auto today = g.inv.getFinancialSummary(1);
    const std::size_t alerts = g.inv.getLowStockCount(-1) + g.inv.getOutOfStockCount();

    kpi(g2, RectF(x, y, kw, kh), L"TODAY'S SALES", money(today.totalSalesCents), std::to_wstring(today.saleCount) + L" sale(s) today", kPrimary);
    kpi(g2, RectF(x + kw + gap, y, kw, kh), today.profitIsEstimate ? L"NET PROFIT (EST.)" : L"NET PROFIT", money(today.netProfitCents),
        L"Gross: " + money(today.grossProfitCents, true), today.netProfitCents >= 0 ? kSuccess : kDanger);
    kpi(g2, RectF(x + (kw + gap) * 2, y, kw, kh), L"OPEN RECEIVABLES", money(g.inv.getTotalReceivablesCents()),
        std::to_wstring(g.inv.getOverdueCustomerCount()) + L" overdue customer(s)", kWarning);
    kpi(g2, RectF(x + (kw + gap) * 3, y, kw, kh), L"STOCK & EXPIRY ALERTS", std::to_wstring(alerts) + L" / " + std::to_wstring(g.inv.getExpiringItems(30).size()),
        std::to_wstring(g.inv.getItemCount()) + L" SKUs \u2022 " + std::to_wstring(g.inv.getTotalUnits()) + L" units", kDanger);

    // Smart Advisor Banner (max 2 concise cards!)
    const float ay = y + kh + gap, ah = S(60), aw = (w - gap) * 0.5f;
    RectF adv1(x, ay, aw, ah); fillRR(g2, adv1, S(10), kPrimarySoft); strokeRR(g2, adv1, S(10), Color(255, 199, 210, 254));
    txt(g2, L"SMART TIP", fB, kPrimary, RectF(adv1.X + S(14), adv1.Y + S(10), S(90), S(16)));
    txt(g2, alerts > 0 ? (std::to_wstring(alerts) + L" product(s) need restocking. Use Purchase Orders -> Auto-Reorder.")
                       : L"Inventory levels look healthy today!", fS, kTextMain, RectF(adv1.X + S(14), adv1.Y + S(28), aw - S(28), S(20)));
    RectF adv2(x + aw + gap, ay, aw, ah); fillRR(g2, adv2, S(10), today.profitIsEstimate ? kWarningSoft : kSuccessSoft);
    txt(g2, today.profitIsEstimate ? L"PROFIT ACCURACY" : L"COGS STATUS", fB, today.profitIsEstimate ? kWarning : kSuccess, RectF(adv2.X + S(14), adv2.Y + S(10), S(140), S(16)));
    txt(g2, today.profitIsEstimate ? L"Some sold items lacked cost price — profit shown as estimate."
                                   : L"All sold items have cost price set — exact profit reporting active.", fS, kTextMain, RectF(adv2.X + S(14), adv2.Y + S(28), aw - S(28), S(20)));

    // Lower split: Low-stock alerts + Recent Sales
    const float by = ay + ah + gap, bh = std::max(S(180), h - (by - y));
    RectF lc(x, by, aw, bh); card(g2, lc);
    txt(g2, L"Low Stock & Reorder Queue", fT, kTextMain, RectF(lc.X + S(18), lc.Y + S(14), S(260), S(22)));
    const auto lows = g.inv.getLowStockItems();
    float ry = lc.Y + S(46);
    if (lows.empty()) txt(g2, L"No low-stock items right now.", fS, kSuccess, RectF(lc.X, ry, lc.Width, bh - S(60)), StringAlignmentCenter);
    else for (std::size_t i = 0; i < lows.size() && ry + S(36) < lc.Y + lc.Height - S(8); ++i) {
        const auto& it = lows[i];
        txt(g2, W(it.itemName), fB, kTextMain, RectF(lc.X + S(18), ry, lc.Width * 0.50f, S(34)));
        txt(g2, std::to_wstring(it.quantity) + L" / " + std::to_wstring(it.minStockLevel), fS, it.quantity == 0 ? kDanger : kWarning,
            RectF(lc.X + lc.Width * 0.52f, ry, lc.Width * 0.20f, S(34)), StringAlignmentFar);
        btn(g2, RectF(lc.X + lc.Width - S(86), ry + S(5), S(68), S(24)), L"Restock", fS, H_ROW_MOVE, it.itemCode, false);
        ry += S(38);
    }

    RectF rc(x + aw + gap, by, aw, bh); card(g2, rc);
    txt(g2, L"Recent Sales", fT, kTextMain, RectF(rc.X + S(18), rc.Y + S(14), S(200), S(22)));
    const auto& sales = g.inv.getSales();
    ry = rc.Y + S(46);
    if (sales.empty()) txt(g2, L"No sales recorded yet. Open POS Checkout!", fS, kTextMuted, RectF(rc.X, ry, rc.Width, bh - S(60)), StringAlignmentCenter);
    else for (std::size_t i = 0; i < sales.size() && ry + S(36) < rc.Y + rc.Height - S(8); ++i) {
        const auto& s = sales[i];
        txt(g2, W(s.invoiceNumber), fB, s.isRefunded ? kDanger : kPrimary, RectF(rc.X + S(18), ry, S(118), S(34)));
        txt(g2, W(s.customerName), fS, kTextMuted, RectF(rc.X + S(140), ry, rc.Width - S(280), S(34)));
        txt(g2, money(s.totalCents), fB, kTextMain, RectF(rc.X + rc.Width - S(132), ry, S(114), S(34)), StringAlignmentFar);
        ry += S(38);
    }
}

void renderPOS(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI");
    Font fT(&fam, S(14.5f), FontStyleBold, UnitPixel);
    Font fS(&fam, S(11.5f), FontStyleRegular, UnitPixel);
    Font fB(&fam, S(12), FontStyleBold, UnitPixel);
    Font fBig(&fam, S(20), FontStyleBold, UnitPixel);

    // Sub-tabs: Checkout | Sales History
    const float th = S(34);
    btn(g2, RectF(x, y, S(126), th), L"Checkout", fB, H_POS_TAB_CHECKOUT, 0, g.posTab == 0);
    btn(g2, RectF(x + S(134), y, S(136), th), L"Sales History", fB, H_POS_TAB_HISTORY, 0, g.posTab == 1);
    if (g.lastSaleId > 0) {
        btn(g2, RectF(x + w - S(308), y, S(96), th), L"58mm Rcpt", fS, H_SALE_RCPT_58, g.lastSaleId);
        btn(g2, RectF(x + w - S(204), y, S(96), th), L"80mm Rcpt", fS, H_SALE_RCPT_80, g.lastSaleId);
        btn(g2, RectF(x + w - S(100), y, S(100), th), L"A4 Invoice", fS, H_SALE_INVOICE, g.lastSaleId, true);
    }

    const float cy = y + th + S(12), ch = h - th - S(12);
    if (g.posTab == 1) {
        RectF c(x, cy, w, ch); card(g2, c);
        float ry = c.Y + S(16);
        const auto& sales = g.inv.getSales();
        if (sales.empty()) txt(g2, L"No sales yet.", fS, kTextMuted, c, StringAlignmentCenter);
        else for (std::size_t i = 0; i < sales.size() && ry + S(42) < c.Y + c.Height - S(8); ++i) {
            const auto& s = sales[i];
            txt(g2, W(s.invoiceNumber), fB, s.isRefunded ? kDanger : kPrimary, RectF(c.X + S(16), ry, S(116), S(38)));
            txt(g2, W(s.customerName) + L" \u2022 " + W(Inventory::paymentMethodLabel(s.paymentMethod)) + (s.isRefunded ? L" [REFUNDED]" : L""),
                fS, kTextMuted, RectF(c.X + S(136), ry, c.Width * 0.34f, S(38)));
            txt(g2, money(s.totalCents), fB, kTextMain, RectF(c.X + c.Width * 0.50f, ry, S(126), S(38)), StringAlignmentFar);
            btn(g2, RectF(c.X + c.Width - S(286), ry + S(6), S(62), S(26)), L"58mm", fS, H_SALE_RCPT_58, s.id);
            btn(g2, RectF(c.X + c.Width - S(218), ry + S(6), S(62), S(26)), L"80mm", fS, H_SALE_RCPT_80, s.id);
            btn(g2, RectF(c.X + c.Width - S(150), ry + S(6), S(66), S(26)), L"Invoice", fS, H_SALE_INVOICE, s.id);
            if (!s.isRefunded && g.inv.hasPermission(Permission::RefundSales))
                btn(g2, RectF(c.X + c.Width - S(78), ry + S(6), S(62), S(26)), L"Refund", fS, H_SALE_REFUND, s.id, false, true);
            ry += S(44);
        }
        return;
    }

    // Checkout: Left product picker, Right Cart + Payment
    const float gap = S(14), rW = S(390), lW = w - rW - gap;
    RectF lc(x, cy, lW, ch); card(g2, lc);
    txt(g2, L"Products (Click or scan barcode + Enter)", fT, kTextMain, RectF(lc.X + S(16), lc.Y + S(12), lW - S(32), S(22)));
    float ry = lc.Y + S(42);
    for (std::size_t i = 0; i < g.viewItems.size() && ry + S(44) < lc.Y + lc.Height - S(8); ++i) {
        const auto& it = g.viewItems[i];
        RectF pr(lc.X + S(12), ry, lW - S(24), S(40));
        const int idx = static_cast<int>(g.hits.size()); addHit(pr, H_POS_ADD_CART, it.itemCode);
        fillRR(g2, pr, S(8), hov(idx) ? kPrimarySoft : kBgApp);
        txt(g2, W(it.itemName) + L"  [" + W(it.sku) + L"]", fB, kTextMain, RectF(pr.X + S(12), pr.Y, pr.Width * 0.56f, pr.Height));
        txt(g2, std::to_wstring(it.quantity) + L" " + W(it.unit), fS, it.quantity == 0 ? kDanger : kTextMuted,
            RectF(pr.X + pr.Width * 0.56f, pr.Y, pr.Width * 0.16f, pr.Height), StringAlignmentFar);
        txt(g2, moneyD(it.price), fB, kPrimary, RectF(pr.X + pr.Width * 0.72f, pr.Y, pr.Width * 0.25f, pr.Height), StringAlignmentFar);
        ry += S(44);
    }

    RectF rc(x + lW + gap, cy, rW, ch); card(g2, rc);
    txt(g2, L"Shopping Cart", fT, kTextMain, RectF(rc.X + S(16), rc.Y + S(12), S(160), S(22)));
    if (!g.cart.empty()) btn(g2, RectF(rc.X + rW - S(72), rc.Y + S(10), S(56), S(24)), L"Clear", fS, H_POS_CART_CLEAR, 0, false, true);

    float cy2 = rc.Y + S(40);
    MoneyCents::Cents subtotal = 0;
    const float cartMaxY = rc.Y + ch - S(270);
    if (g.cart.empty()) txt(g2, L"Tap a product to add to cart", fS, kTextMuted, RectF(rc.X, cy2, rW, cartMaxY - cy2), StringAlignmentCenter);
    else for (std::size_t i = 0; i < g.cart.size() && cy2 + S(32) < cartMaxY; ++i) {
        const auto& ci = g.cart[i];
        subtotal += ci.unitPriceCents * ci.quantity;
        txt(g2, W(ci.itemName), fB, kTextMain, RectF(rc.X + S(14), cy2, rW - S(196), S(30)));
        btn(g2, RectF(rc.X + rW - S(178), cy2 + S(3), S(24), S(24)), L"-", fB, H_POS_CART_MINUS, ci.itemCode);
        txt(g2, std::to_wstring(ci.quantity), fB, kTextMain, RectF(rc.X + rW - S(152), cy2, S(24), S(30)), StringAlignmentCenter);
        btn(g2, RectF(rc.X + rW - S(126), cy2 + S(3), S(24), S(24)), L"+", fB, H_POS_CART_PLUS, ci.itemCode);
        txt(g2, money(ci.unitPriceCents * ci.quantity), fS, kTextMain, RectF(rc.X + rW - S(100), cy2, S(68), S(30)), StringAlignmentFar);
        btn(g2, RectF(rc.X + rW - S(28), cy2 + S(3), S(20), S(24)), L"\u00D7", fB, H_POS_CART_REM, ci.itemCode, false, true);
        cy2 += S(33);
    }

    // Checkout controls anchored at bottom
    const float fx = rc.X + S(14), fw = rW - S(28);
    float fy = rc.Y + ch - S(262);
    Pen div(kHair, 1.0f); g2.DrawLine(&div, fx, fy - S(6), fx + fw, fy - S(6));

    // Customer dropdown
    if (g.hPosCust) MoveWindow(g.hPosCust, static_cast<int>(fx), static_cast<int>(fy), static_cast<int>(fw), static_cast<int>(S(26)), TRUE);
    fy += S(34);

    // Discount & Tendered inputs
    txt(g2, L"DISCOUNT", fS, kTextMuted, RectF(fx, fy, fw * 0.46f, S(14)));
    txt(g2, L"TENDERED (CASH)", fS, kTextMuted, RectF(fx + fw * 0.52f, fy, fw * 0.48f, S(14)));
    fy += S(16);
    strokeRR(g2, RectF(fx, fy, fw * 0.46f, S(28)), S(6), kBorder, 1.0f);
    strokeRR(g2, RectF(fx + fw * 0.52f, fy, fw * 0.48f, S(28)), S(6), kBorder, 1.0f);
    if (g.hPosDisc) MoveWindow(g.hPosDisc, static_cast<int>(fx + S(8)), static_cast<int>(fy + S(4)), static_cast<int>(fw * 0.46f - S(16)), static_cast<int>(S(20)), TRUE);
    if (g.hPosTender) MoveWindow(g.hPosTender, static_cast<int>(fx + fw * 0.52f + S(8)), static_cast<int>(fy + S(4)), static_cast<int>(fw * 0.48f - S(16)), static_cast<int>(S(20)), TRUE);
    fy += S(36);

    // Payment method pills (2 rows of 3)
    const PaymentMethod ms[6] = {PaymentMethod::Cash, PaymentMethod::Telebirr, PaymentMethod::CbeBirr,
                                 PaymentMethod::BankTransfer, PaymentMethod::Credit, PaymentMethod::Other};
    const float pw = (fw - S(8)) / 3;
    for (int i = 0; i < 6; ++i) {
        const float px = fx + (i % 3) * (pw + S(4)), py = fy + (i / 3) * S(28);
        btn(g2, RectF(px, py, pw, S(24)), W(Inventory::paymentMethodLabel(ms[i])), fS, H_POS_METHOD, static_cast<int>(ms[i]), g.posMethod == ms[i]);
    }
    fy += S(62);

    // Tax toggle + live total
    const MoneyCents::Cents disc = g.hPosDisc ? std::min(subtotal, parseCents(getTxt(g.hPosDisc))) : 0;
    const MoneyCents::Cents tax = g.posApplyTax ? MoneyCents::percentOf(subtotal - disc, g.inv.getSettings().taxRatePct) : 0;
    const MoneyCents::Cents total = subtotal - disc + tax;
    btn(g2, RectF(fx, fy, S(128), S(24)), (g.posApplyTax ? L"VAT ON (" : L"VAT OFF (") + fmtD(g.inv.getSettings().taxRatePct) + L"%)", fS, H_POS_TAX_TOGGLE, 0, g.posApplyTax);
    txt(g2, L"Sub: " + money(subtotal), fS, kTextMuted, RectF(fx + S(132), fy, fw - S(132), S(24)), StringAlignmentFar);
    fy += S(28);
    txt(g2, L"TOTAL", fB, kTextMuted, RectF(fx, fy, S(80), S(28)));
    txt(g2, money(total), fBig, kTextMain, RectF(fx + S(80), fy, fw - S(80), S(28)), StringAlignmentFar);
    fy += S(34);
    btn(g2, RectF(fx, fy, fw, S(40)), L"COMPLETE SALE", fB, H_POS_COMPLETE, 0, true);
}

void renderInventory(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI");
    Font fB(&fam, S(11.8f), FontStyleBold, UnitPixel);
    Font fS(&fam, S(11), FontStyleRegular, UnitPixel);
    Font fCh(&fam, S(9.8f), FontStyleBold, UnitPixel);

    RectF c(x, y, w, h); card(g2, c);
    // Filter tabs
    const wchar_t* fl[] = {L"All", L"In Stock", L"Low", L"Out", L"Expiring"};
    float tx = c.X + S(14);
    for (int i = 0; i < 5; ++i) {
        btn(g2, RectF(tx, c.Y + S(12), S(74), S(28)), fl[i], fS, H_INV_FILTER, i, static_cast<int>(g.stockFilter) == i);
        tx += S(78);
    }
    // Right tools
    float rx = c.X + c.Width - S(14);
    auto tb = [&](const wchar_t* l, float bw, HitKind k) { rx -= S(bw); btn(g2, RectF(rx, c.Y + S(12), S(bw), S(28)), l, fS, k, 0); rx -= S(6); };
    tb(L"Export", 58, H_INV_EXPORT);
    tb(L"Import", 58, H_INV_IMPORT);
    tb(L"Count", 56, H_INV_COUNT);
    tb(g.sortAsc ? L"\u25B2" : L"\u25BC", 30, H_INV_DIR);
    tb(L"Sort\u25BE", 56, H_INV_SORT);
    tb(L"Cat\u25BE", 54, H_INV_CAT);

    // Header
    const float hy = c.Y + S(50), px = c.X + S(14), uw = c.Width - S(28);
    SolidBrush hb(kBgApp); g2.FillRectangle(&hb, c.X + 1, hy, c.Width - 2, S(34));
    txt(g2, L"SKU / CODE", fB, kTextMuted, RectF(px, hy, uw * 0.11f, S(34)));
    txt(g2, L"PRODUCT / BATCH", fB, kTextMuted, RectF(px + uw * 0.11f, hy, uw * 0.23f, S(34)));
    txt(g2, L"STOCK / LOCS", fB, kTextMuted, RectF(px + uw * 0.34f, hy, uw * 0.13f, S(34)), StringAlignmentFar);
    txt(g2, L"SELL / COST", fB, kTextMuted, RectF(px + uw * 0.47f, hy, uw * 0.14f, S(34)), StringAlignmentFar);
    txt(g2, L"STATUS", fB, kTextMuted, RectF(px + uw * 0.62f, hy, uw * 0.11f, S(34)), StringAlignmentCenter);
    txt(g2, L"ACTIONS", fB, kTextMuted, RectF(px + uw * 0.73f, hy, uw * 0.27f, S(34)), StringAlignmentFar);

    const std::size_t startIdx = static_cast<std::size_t>(g.invPage * kPageSize);
    const std::size_t endIdx = std::min(g.viewItems.size(), startIdx + kPageSize);
    float ry = hy + S(36);
    Pen sep(kHair, 1.0f);
    for (std::size_t i = startIdx; i < endIdx && ry + S(46) < c.Y + c.Height - S(38); ++i) {
        const auto& it = g.viewItems[i];
        RectF rr(c.X + 1, ry, c.Width - 2, S(46));
        const int ri = static_cast<int>(g.hits.size()); addHit(rr, H_ROW, it.itemCode);
        if (it.itemCode == g.selectedCode) fillRR(g2, rr, 0, kPrimarySoft);
        else if (hov(ri)) fillRR(g2, rr, 0, Color(255, 248, 250, 252));
        g2.DrawLine(&sep, px, ry + S(45), px + uw, ry + S(45));

        txt(g2, W(it.sku), fB, kPrimary, RectF(px, ry + S(6), uw * 0.11f, S(18)));
        txt(g2, L"#" + std::to_wstring(it.itemCode), fS, kTextMuted, RectF(px, ry + S(24), uw * 0.11f, S(14)));
        txt(g2, W(it.itemName), fB, kTextMain, RectF(px + uw * 0.11f, ry + S(6), uw * 0.23f, S(18)));
        txt(g2, W(it.category) + (it.batchNumber.empty() ? L"" : (L" \u2022 " + W(it.batchNumber))) +
                (it.expiryDate.empty() ? L"" : (L" \u2022 Exp " + W(it.expiryDate))), fS, kTextMuted, RectF(px + uw * 0.11f, ry + S(24), uw * 0.23f, S(14)));
        const bool out = it.quantity == 0, low = g.inv.isItemLowStock(it);
        txt(g2, std::to_wstring(it.quantity) + L" " + W(it.unit), fB, out ? kDanger : (low ? kWarning : kTextMain),
            RectF(px + uw * 0.34f, ry + S(6), uw * 0.13f, S(18)), StringAlignmentFar);
        txt(g2, std::to_wstring(it.locationStocks.size()) + L" loc \u2022 " + W(it.location), fS, kTextMuted,
            RectF(px + uw * 0.34f, ry + S(24), uw * 0.13f, S(14)), StringAlignmentFar);
        txt(g2, moneyD(it.price), fB, kTextMain, RectF(px + uw * 0.47f, ry + S(6), uw * 0.14f, S(18)), StringAlignmentFar);
        txt(g2, L"cost " + moneyD(it.costPrice, true), fS, kTextMuted, RectF(px + uw * 0.47f, ry + S(24), uw * 0.14f, S(14)), StringAlignmentFar);
        badge(g2, RectF(px + uw * 0.62f + (uw * 0.11f - S(76)) * 0.5f, ry + S(12), S(76), S(22)),
              out ? L"Out" : (low ? L"Low Stock" : L"In Stock"),
              out ? kDangerSoft : (low ? kWarningSoft : kSuccessSoft), out ? kDanger : (low ? kWarning : kSuccess), fCh);

        float ax = px + uw;
        auto ab = [&](const wchar_t* l, float bw, HitKind k, bool dng = false) { ax -= S(bw); btn(g2, RectF(ax, ry + S(10), S(bw), S(25)), l, fS, k, it.itemCode, false, dng); ax -= S(4); };
        if (g.inv.hasPermission(Permission::DeleteProducts)) ab(L"Del", 34, H_ROW_DELETE, true);
        ab(L"Ret", 34, H_INV_TRANSFER == H_NONE ? H_ROW_SUP_RET : H_ROW_SUP_RET);
        ab(L"BC", 30, H_ROW_BARCODE);
        if (g.inv.hasPermission(Permission::ManageProducts)) {
            ab(L"Xfr", 32, H_INV_TRANSFER);
            ab(L"+/-", 32, H_ROW_MOVE);
            ab(L"Edit", 38, H_ROW_EDIT);
        }
        ry += S(46);
    }

    // Pagination footer
    const int totalPg = std::max(1, static_cast<int>((g.viewItems.size() + kPageSize - 1) / kPageSize));
    const float fy = c.Y + c.Height - S(36);
    txt(g2, L"Page " + std::to_wstring(g.invPage + 1) + L" of " + std::to_wstring(totalPg) + L"  (" + std::to_wstring(g.viewItems.size()) + L" items)",
        fS, kTextMuted, RectF(px, fy, uw * 0.6f, S(30)));
    btn(g2, RectF(px + uw - S(128), fy + S(2), S(60), S(26)), L"Prev", fS, H_INV_PAGE_PREV, 0);
    btn(g2, RectF(px + uw - S(62), fy + S(2), S(60), S(26)), L"Next", fS, H_INV_PAGE_NEXT, 0);
}

void renderCustomers(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI"); Font fB(&fam, S(12), FontStyleBold, UnitPixel); Font fS(&fam, S(11), FontStyleRegular, UnitPixel); Font fCh(&fam, S(9.8f), FontStyleBold, UnitPixel);
    RectF c(x, y, w, h); card(g2, c);
    btn(g2, RectF(c.X + S(16), c.Y + S(12), S(82), S(28)), L"Active", fS, H_CUST_TAB, 0, g.custTab == 0);
    btn(g2, RectF(c.X + S(104), c.Y + S(12), S(82), S(28)), L"Cleared", fS, H_CUST_TAB, 1, g.custTab == 1);
    btn(g2, RectF(c.X + S(192), c.Y + S(12), S(86), S(28)), L"Archived", fS, H_CUST_TAB, 2, g.custTab == 2);
    btn(g2, RectF(c.X + c.Width - S(146), c.Y + S(12), S(130), S(30)), L"+ Add Customer", fB, H_CUST_ADD, 0, true);

    float ry = c.Y + S(56);
    for (const auto& cu : g.inv.getCustomers()) {
        if (g.custTab == 2 && !cu.isArchived) continue;
        if (g.custTab == 1 && (cu.isArchived || cu.debtCents > 0)) continue;
        if (g.custTab == 0 && cu.isArchived) continue;
        if (ry + S(52) > c.Y + c.Height - S(8)) break;

        txt(g2, W(cu.name), fB, kTextMain, RectF(c.X + S(18), ry + S(6), w * 0.25f, S(18)));
        txt(g2, W(cu.phone) + L" \u2022 " + W(cu.address), fS, kTextMuted, RectF(c.X + S(18), ry + S(24), w * 0.28f, S(16)));
        const CustomerTrust tr = Inventory::evaluateCustomerTrust(cu);
        const Color tbg = tr == CustomerTrust::Reliable ? kSuccessSoft : (tr == CustomerTrust::LateRisk ? kDangerSoft : kNeutralSoft);
        const Color tfg = tr == CustomerTrust::Reliable ? kSuccess : (tr == CustomerTrust::LateRisk ? kDanger : kTextMuted);
        badge(g2, RectF(c.X + w * 0.34f, ry + S(13), S(78), S(22)), W(Inventory::customerTrustLabel(tr)), tbg, tfg, fCh);
        txt(g2, money(cu.debtCents), fB, cu.debtCents > 0 ? kDanger : kSuccess, RectF(c.X + w * 0.44f, ry, w * 0.16f, S(48)), StringAlignmentFar);
        if (Inventory::isCustomerOverdue(cu)) badge(g2, RectF(c.X + w * 0.62f, ry + S(13), S(68), S(22)), L"OVERDUE", kDangerSoft, kDanger, fCh);

        float ax = c.X + w - S(16);
        auto ab = [&](const wchar_t* l, float bw, HitKind k, bool p = false, bool dg = false) { ax -= S(bw); btn(g2, RectF(ax, ry + S(11), S(bw), S(26)), l, fS, k, cu.id, p, dg); ax -= S(5); };
        ab(cu.isArchived ? L"Restore" : L"Archive", 62, H_CUST_ARCHIVE, false, false);
        ab(L"History", 58, H_CUST_HISTORY);
        ab(L"Credit", 52, H_CUST_CREDIT);
        if (cu.debtCents > 0) ab(L"Repay", 54, H_CUST_REPAY, true);
        ab(L"Edit", 42, H_CUST_EDIT);
        ry += S(52);
    }
}

void renderSuppliers(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI"); Font fB(&fam, S(12), FontStyleBold, UnitPixel); Font fS(&fam, S(11), FontStyleRegular, UnitPixel);
    RectF c(x, y, w, h); card(g2, c);
    txt(g2, L"Suppliers & Regional Wholesale Hubs", fB, kTextMain, RectF(c.X + S(18), c.Y + S(16), S(300), S(24)));
    btn(g2, RectF(c.X + w - S(146), c.Y + S(12), S(130), S(30)), L"+ Add Supplier", fB, H_SUP_ADD, 0, true);
    float ry = c.Y + S(58);
    for (const auto& s : g.inv.getSuppliers()) {
        if (ry + S(50) > c.Y + c.Height - S(8)) break;
        txt(g2, W(s.name), fB, kTextMain, RectF(c.X + S(18), ry + S(6), w * 0.25f, S(18)));
        txt(g2, W(s.hub.empty() ? s.address : s.hub), fS, kPrimary, RectF(c.X + S(18), ry + S(24), w * 0.25f, S(16)));
        txt(g2, W(s.contactPerson) + L" \u2022 " + W(s.phone), fS, kTextMuted, RectF(c.X + w * 0.28f, ry, w * 0.28f, S(46)));
        btn(g2, RectF(c.X + w * 0.60f, ry + S(10), S(86), S(26)), std::to_wstring(g.inv.getProductCountForSupplier(s.id)) + L" Items", fS, H_SUP_FILTER, s.id);
        txt(g2, std::to_wstring(g.inv.getOpenPoCountForSupplier(s.id)) + L" open PO", fS, kWarning, RectF(c.X + w * 0.72f, ry, S(80), S(46)));
        btn(g2, RectF(c.X + w - S(116), ry + S(10), S(48), S(26)), L"Edit", fS, H_SUP_EDIT, s.id);
        btn(g2, RectF(c.X + w - S(62), ry + S(10), S(46), S(26)), L"Del", fS, H_SUP_DEL, s.id, false, true);
        ry += S(50);
    }
}

void renderPOs(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI"); Font fB(&fam, S(12), FontStyleBold, UnitPixel); Font fS(&fam, S(11), FontStyleRegular, UnitPixel); Font fCh(&fam, S(9.8f), FontStyleBold, UnitPixel);
    RectF c(x, y, w, h); card(g2, c);
    txt(g2, L"Purchase Orders (Supports Partial Receiving)", fB, kTextMain, RectF(c.X + S(18), c.Y + S(16), S(320), S(24)));
    btn(g2, RectF(c.X + w - S(298), c.Y + S(12), S(142), S(30)), L"Auto-Reorder Low", fS, H_PO_AUTO, 0);
    btn(g2, RectF(c.X + w - S(148), c.Y + S(12), S(132), S(30)), L"+ New PO", fB, H_PO_NEW, 0, true);
    float ry = c.Y + S(58);
    for (const auto& po : g.inv.getPurchaseOrders()) {
        if (ry + S(54) > c.Y + c.Height - S(8)) break;
        int ord=0, rec=0; double cost=0; for (const auto& li : po.items) { ord+=li.orderedQty; rec+=li.receivedQty; cost+=li.orderedQty*li.unitCost; }
        txt(g2, W(po.orderNumber), fB, kPrimary, RectF(c.X + S(18), ry + S(6), S(110), S(18)));
        txt(g2, W(po.orderDate), fS, kTextMuted, RectF(c.X + S(18), ry + S(24), S(110), S(16)));
        txt(g2, W(g.inv.getSupplierName(po.supplierId)), fB, kTextMain, RectF(c.X + S(132), ry + S(6), w * 0.24f, S(18)));
        txt(g2, std::to_wstring(rec) + L" / " + std::to_wstring(ord) + L" units received", fS, kTextMuted, RectF(c.X + S(132), ry + S(24), w * 0.24f, S(16)));
        txt(g2, moneyD(cost), fB, kTextMain, RectF(c.X + w * 0.44f, ry, S(124), S(48)), StringAlignmentFar);
        badge(g2, RectF(c.X + w * 0.59f, ry + S(13), S(78), S(22)), W(Inventory::poStatusLabel(po.status)),
              po.status == POStatus::Received ? kSuccessSoft : (po.status == POStatus::Cancelled ? kDangerSoft : kWarningSoft),
              po.status == POStatus::Received ? kSuccess : (po.status == POStatus::Cancelled ? kDanger : kWarning), fCh);
        float ax = c.X + w - S(16);
        auto ab = [&](const wchar_t* l, float bw, HitKind k, bool p = false, bool dg = false) { ax -= S(bw); btn(g2, RectF(ax, ry + S(11), S(bw), S(26)), l, fS, k, po.id, p, dg); ax -= S(5); };
        if (po.status == POStatus::Pending || po.status == POStatus::Partial) {
            ab(L"Cancel", 54, H_PO_CANCEL, false, true);
            ab(L"Recv All", 62, H_PO_RECV_ALL, true);
            ab(L"Partial", 56, H_PO_RECV_PART);
        }
        ab(L"Copy SMS", 68, H_PO_COPY_SMS);
        ry += S(54);
    }
}

void renderFinance(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI"); Font fT(&fam, S(14.5f), FontStyleBold, UnitPixel); Font fB(&fam, S(12), FontStyleBold, UnitPixel); Font fS(&fam, S(11), FontStyleRegular, UnitPixel);
    btn(g2, RectF(x, y, S(76), S(28)), L"Today", fS, H_FIN_PERIOD, 1, g.finDays == 1);
    btn(g2, RectF(x + S(82), y, S(76), S(28)), L"7 Days", fS, H_FIN_PERIOD, 7, g.finDays == 7);
    btn(g2, RectF(x + S(164), y, S(82), S(28)), L"30 Days", fS, H_FIN_PERIOD, 30, g.finDays == 30);
    btn(g2, RectF(x + w - S(268), y, S(126), S(28)), L"+ Add Expense", fS, H_FIN_ADD_EXP, 0, true);
    btn(g2, RectF(x + w - S(136), y, S(136), S(28)), L"Print Finance PDF", fS, H_FIN_PRINT, 0);

    const auto fs = g.inv.getFinancialSummary(g.finDays);
    const float gap = S(14), ky = y + S(40), kh = S(96), kw = (w - gap * 3) / 4;
    kpi(g2, RectF(x, ky, kw, kh), L"TOTAL SALES", money(fs.totalSalesCents), std::to_wstring(fs.saleCount) + L" sales", kPrimary);
    kpi(g2, RectF(x + kw + gap, ky, kw, kh), fs.profitIsEstimate ? L"GROSS PROFIT (EST.)" : L"GROSS PROFIT", money(fs.grossProfitCents), L"COGS: " + money(fs.cogsCents, true), kTeal);
    kpi(g2, RectF(x + (kw + gap) * 2, ky, kw, kh), L"OPERATING EXPENSES", money(fs.operatingExpensesCents), L"Purchases: " + money(fs.purchaseExpensesCents, true), kWarning);
    kpi(g2, RectF(x + (kw + gap) * 3, ky, kw, kh), L"NET PROFIT", money(fs.netProfitCents), L"Repayments: " + money(fs.creditRepaymentsCents, true), fs.netProfitCents >= 0 ? kSuccess : kDanger);

    // Register & Expenses split
    const float by = ky + kh + gap, bh = h - (by - y), half = (w - gap) * 0.5f;
    RectF regC(x, by, half, bh); card(g2, regC);
    txt(g2, L"Cash Register Reconciliation", fT, kTextMain, RectF(regC.X + S(18), regC.Y + S(14), S(260), S(22)));
    const CashRegisterSession* openR = g.inv.getOpenRegister();
    if (!openR) {
        txt(g2, L"Register is currently closed.", fS, kTextMuted, RectF(regC.X + S(18), regC.Y + S(52), half - S(36), S(24)));
        btn(g2, RectF(regC.X + S(18), regC.Y + S(84), S(160), S(36)), L"Open Register Shift", fB, H_FIN_REG_OPEN, 0, true);
    } else {
        const auto expCash = g.inv.getExpectedRegisterCashCents();
        txt(g2, L"Opened: " + W(openR->openedAt) + L" by " + W(openR->openedBy), fS, kTextMuted, RectF(regC.X + S(18), regC.Y + S(44), half - S(36), S(18)));
        txt(g2, L"Opening Balance: " + money(openR->openingBalanceCents), fB, kTextMain, RectF(regC.X + S(18), regC.Y + S(70), half - S(36), S(22)));
        txt(g2, L"Expected Cash in Drawer: " + money(expCash), fB, kPrimary, RectF(regC.X + S(18), regC.Y + S(96), half - S(36), S(24)));
        btn(g2, RectF(regC.X + S(18), regC.Y + S(132), S(92), S(30)), L"Cash In", fS, H_FIN_REG_IN, 0);
        btn(g2, RectF(regC.X + S(116), regC.Y + S(132), S(92), S(30)), L"Cash Out", fS, H_FIN_REG_OUT, 0);
        btn(g2, RectF(regC.X + S(214), regC.Y + S(132), S(128), S(30)), L"Close & Reconcile", fS, H_FIN_REG_CLOSE, 0, true);
    }
    // Payment channels summary
    float py = regC.Y + S(188);
    txt(g2, L"Payment Channel Breakdown", fB, kTextMain, RectF(regC.X + S(18), py, half - S(36), S(22))); py += S(26);
    const std::pair<const wchar_t*, MoneyCents::Cents> chs[] = {
        {L"Cash Sales", fs.cashSalesCents}, {L"Telebirr", fs.telebirrSalesCents},
        {L"CBE Birr", fs.cbeSalesCents}, {L"Bank Transfer", fs.bankSalesCents}, {L"Credit (Receivables)", fs.creditSalesCents}
    };
    for (const auto& ch : chs) {
        txt(g2, ch.first, fS, kTextMuted, RectF(regC.X + S(18), py, half * 0.55f, S(22)));
        txt(g2, money(ch.second), fB, kTextMain, RectF(regC.X + S(18), py, half - S(36), S(22)), StringAlignmentFar);
        py += S(23);
    }

    RectF expC(x + half + gap, by, half, bh); card(g2, expC);
    txt(g2, L"Operating Expenses", fT, kTextMain, RectF(expC.X + S(18), expC.Y + S(14), S(220), S(22)));
    float ry = expC.Y + S(46);
    for (const auto& e : g.inv.getExpenses()) {
        if (ry + S(36) > expC.Y + expC.Height - S(8)) break;
        txt(g2, W(Inventory::expenseCategoryLabel(e.category)) + (e.isVoided ? L" [VOID]" : L""), fB, e.isVoided ? kTextMuted : kTextMain, RectF(expC.X + S(18), ry, half * 0.34f, S(34)));
        txt(g2, W(e.note), fS, kTextMuted, RectF(expC.X + half * 0.36f, ry, half * 0.28f, S(34)));
        txt(g2, money(e.amountCents), fB, e.isVoided ? kTextMuted : kDanger, RectF(expC.X + half * 0.64f, ry, S(104), S(34)), StringAlignmentFar);
        btn(g2, RectF(expC.X + half - S(64), ry + S(5), S(48), S(24)), e.isVoided ? L"Undo" : L"Void", fS, H_FIN_VOID_EXP, e.id);
        ry += S(36);
    }
}

void renderReports(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI"); Font fT(&fam, S(15.5f), FontStyleBold, UnitPixel); Font fB(&fam, S(12.2f), FontStyleBold, UnitPixel); Font fS(&fam, S(11.5f), FontStyleRegular, UnitPixel);
    RectF c(x, y, w, h); card(g2, c);
    txt(g2, L"Printable Reports, Invoices & CSV Exports", fT, kTextMain, RectF(c.X + S(24), c.Y + S(20), w - S(48), S(26)));
    const struct { const wchar_t* t; const wchar_t* d; HitKind k; bool p; } items[] = {
        {L"Inventory & Valuation PDF Report", L"Multi-location stock, batch/expiry & profit table", H_REP_INV_PDF, true},
        {L"Daily Financial Statement (PDF)",  L"Today's sales, channels, COGS, expenses & net profit", H_REP_FIN_DAY, false},
        {L"Weekly Financial Statement (PDF)", L"Last 7 days revenue, profit & receivables", H_REP_FIN_WK, false},
        {L"Monthly Financial Statement (PDF)",L"Last 30 days complete P&L statement", H_REP_FIN_MO, false},
        {L"Export Full Inventory CSV",        L"16-column RFC-4180 CSV spreadsheet export", H_REP_CSV_INV, false},
        {L"Export Low-Stock Report CSV",      L"Items below per-product min threshold", H_REP_CSV_LOW, false},
        {L"Export Transactions CSV",          L"Complete stock movement audit trail", H_REP_CSV_TX, false}
    };
    float ry = c.Y + S(66);
    for (const auto& it : items) {
        RectF r(c.X + S(24), ry, w - S(48), S(54));
        const int i = static_cast<int>(g.hits.size()); addHit(r, it.k);
        fillRR(g2, r, S(10), it.p ? (hov(i) ? kPrimaryHov : kPrimary) : (hov(i) ? kPrimarySoft : kBgApp));
        if (!it.p) strokeRR(g2, r, S(10), kBorder, 1.0f);
        txt(g2, it.t, fB, it.p ? Color(255, 255, 255, 255) : kTextMain, RectF(r.X + S(18), r.Y + S(8), r.Width - S(36), S(20)));
        txt(g2, it.d, fS, it.p ? Color(225, 255, 255, 255) : kTextMuted, RectF(r.X + S(18), r.Y + S(28), r.Width - S(36), S(16)));
        ry += S(62);
    }
}

void renderAdmin(Graphics& g2, float x, float y, float w, float h) {
    FontFamily fam(L"Segoe UI"); Font fT(&fam, S(15), FontStyleBold, UnitPixel); Font fB(&fam, S(12), FontStyleBold, UnitPixel); Font fS(&fam, S(11), FontStyleRegular, UnitPixel);
    const wchar_t* tabs[] = {L"Settings", L"Users & Roles", L"Audit Log", L"Backup & Demo"};
    float tx = x;
    for (int i = 0; i < 4; ++i) { btn(g2, RectF(tx, y, S(122), S(30)), tabs[i], fB, H_ADM_TAB, i, g.adminTab == i); tx += S(128); }
    RectF c(x, y + S(42), w, h - S(42)); card(g2, c);

    if (g.adminTab == 0) {
        txt(g2, L"Store, Currency, Tax & Break-Even Settings", fT, kTextMain, RectF(c.X + S(24), c.Y + S(18), w - S(48), S(24)));
        const float colW = (w - S(72)) * 0.5f, lx = c.X + S(24), rx = lx + colW + S(24);
        auto fld = [&](const wchar_t* lb, float fx, float fy, HWND he) {
            txt(g2, lb, fS, kTextMuted, RectF(fx, fy - S(16), colW, S(14)));
            strokeRR(g2, RectF(fx, fy, colW, S(34)), S(7), kBorder, 1.0f);
            if (he) MoveWindow(he, static_cast<int>(fx + S(10)), static_cast<int>(fy + S(7)), static_cast<int>(colW - S(20)), static_cast<int>(S(20)), TRUE);
        };
        fld(L"BUSINESS NAME", lx, c.Y + S(74), g.hSetBiz);
        fld(L"ADDRESS", rx, c.Y + S(74), g.hSetAddr);
        fld(L"PHONE", lx, c.Y + S(138), g.hSetPhone);
        fld(L"CURRENCY (e.g. ETB, USD)", rx, c.Y + S(138), g.hSetCur);
        fld(L"TAX / VAT RATE (%)", lx, c.Y + S(202), g.hSetTax);
        fld(L"DEFAULT MIN STOCK", rx, c.Y + S(202), g.hSetMin);
        fld(L"DEFAULT REORDER TARGET", lx, c.Y + S(266), g.hSetReord);
        fld(L"MONTHLY FIXED COST (for Break-Even)", rx, c.Y + S(266), g.hSetFixed);
        if (g.inv.hasPermission(Permission::ManageSettings))
            btn(g2, RectF(lx, c.Y + S(326), S(160), S(38)), L"Save Settings", fB, H_SET_SAVE, 0, true);
    } else if (g.adminTab == 1) {
        txt(g2, L"User Accounts & Role-Based Permissions", fT, kTextMain, RectF(c.X + S(24), c.Y + S(18), S(340), S(24)));
        if (g.inv.hasPermission(Permission::ManageUsers))
            btn(g2, RectF(c.X + w - S(146), c.Y + S(14), S(124), S(30)), L"+ Add User", fB, H_USR_ADD, 0, true);
        float ry = c.Y + S(58);
        for (const auto& u : g.inv.getUsers()) {
            txt(g2, W(u.username) + L" \u2014 " + W(u.fullName), fB, kTextMain, RectF(c.X + S(24), ry, w * 0.40f, S(36)));
            txt(g2, W(Inventory::roleLabel(u.role)) + (u.active ? L" (Active)" : L" (Disabled)"), fS, u.active ? kSuccess : kDanger, RectF(c.X + w * 0.44f, ry, S(160), S(36)));
            if (g.inv.hasPermission(Permission::ManageUsers)) {
                btn(g2, RectF(c.X + w - S(184), ry + S(5), S(86), S(26)), L"Reset Pwd", fS, H_USR_RESET, u.id);
                btn(g2, RectF(c.X + w - S(92), ry + S(5), S(68), S(26)), u.active ? L"Disable" : L"Enable", fS, H_USR_TOGGLE, u.id, false, u.active);
            }
            ry += S(40);
        }
    } else if (g.adminTab == 2) {
        txt(g2, L"User Activity Audit Log", fT, kTextMain, RectF(c.X + S(24), c.Y + S(18), S(280), S(24)));
        float ry = c.Y + S(56);
        for (const auto& a : g.inv.getAuditLog()) {
            if (ry + S(30) > c.Y + c.Height - S(8)) break;
            txt(g2, W(a.timestamp), fS, kTextMuted, RectF(c.X + S(24), ry, S(140), S(28)));
            txt(g2, W(a.username) + L" [" + W(a.role) + L"]", fB, kPrimary, RectF(c.X + S(170), ry, S(150), S(28)));
            txt(g2, W(a.action) + L": " + W(a.detail), fS, kTextMain, RectF(c.X + S(330), ry, w - S(354), S(28)));
            ry += S(30);
        }
    } else {
        txt(g2, L"Atomic Backups, Restore & Demo Suite", fT, kTextMain, RectF(c.X + S(24), c.Y + S(18), w - S(48), S(24)));
        const float bw = w - S(48);
        btn(g2, RectF(c.X + S(24), c.Y + S(64), bw, S(46)), L"Create Timestamped Backup Now (backups/)", fB, H_BK_CREATE, 0, true);
        btn(g2, RectF(c.X + S(24), c.Y + S(122), bw, S(46)), L"Restore from Backup Folder (Validated)", fB, H_BK_RESTORE, 0);
        btn(g2, RectF(c.X + S(24), c.Y + S(180), bw, S(46)), L"Save All Data Files Atomically Now", fB, H_BK_SAVE, 0);
        btn(g2, RectF(c.X + S(24), c.Y + S(238), bw, S(46)), L"Open Different inventory.dat File...", fB, H_BK_OPEN, 0);
        btn(g2, RectF(c.X + S(24), c.Y + S(296), bw, S(46)), L"Load Complete Demo Suite (Suppliers, Products, Customers, PO & Sale)", fB, H_BK_DEMO, 0);
    }
}

void renderFrame(HDC hdc, int w, int h) {
    HDC mem = CreateCompatibleDC(hdc); HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h); HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g2(mem); g2.SetSmoothingMode(SmoothingModeAntiAlias); g2.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.hits.clear();
        const float cw = static_cast<float>(w), ch = static_cast<float>(h);
        if (!g.loggedIn) renderLogin(g2, cw, ch);
        else {
            const float sideW = S(214), topH = S(62);
            SolidBrush bg(kBgApp); g2.FillRectangle(&bg, 0.0f, 0.0f, cw, ch);
            renderSidebar(g2, sideW, ch);
            renderTopBar(g2, sideW, cw, topH);
            const float pad = S(16), cx = sideW + pad, cy = topH + pad, contentW = cw - sideW - pad * 2, contentH = ch - topH - pad * 2;
            switch (g.page) {
                case Page::Dashboard:      renderDashboard(g2, cx, cy, contentW, contentH); break;
                case Page::POS:            renderPOS(g2, cx, cy, contentW, contentH); break;
                case Page::Inventory:      renderInventory(g2, cx, cy, contentW, contentH); break;
                case Page::Customers:      renderCustomers(g2, cx, cy, contentW, contentH); break;
                case Page::Suppliers:      renderSuppliers(g2, cx, cy, contentW, contentH); break;
                case Page::PurchaseOrders: renderPOs(g2, cx, cy, contentW, contentH); break;
                case Page::Finance:        renderFinance(g2, cx, cy, contentW, contentH); break;
                case Page::Reports:        renderReports(g2, cx, cy, contentW, contentH); break;
                case Page::Admin:          renderAdmin(g2, cx, cy, contentW, contentH); break;
            }
        }
        if (g.toastOn) {
            Color acc = g.toastKind == ToastKind::Success ? kSuccess : (g.toastKind == ToastKind::Warning ? kWarning : (g.toastKind == ToastKind::Error ? kDanger : kPrimary));
            RectF tr(cw - S(380) - S(20), ch - S(62), S(380), S(42));
            fillRR(g2, tr, S(10), kBgSide); fillRR(g2, RectF(tr.X + S(10), tr.Y + S(10), S(4), S(22)), S(2), acc);
            FontFamily fam(L"Segoe UI"); Font f(&fam, S(12), FontStyleBold, UnitPixel);
            txt(g2, g.toast, f, Color(255, 255, 255, 255), RectF(tr.X + S(22), tr.Y, tr.Width - S(32), tr.Height));
        }
    }
    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
}

void doLoginSubmit() {
    std::string err;
    if (!g.inv.login(U(getTxt(g.hLogUser)), U(getTxt(g.hLogPass)), err)) {
        g.loginError = W(err); InvalidateRect(g.hwnd, nullptr, FALSE); return;
    }
    g.loggedIn = true; g.loginError.clear(); SetWindowTextW(g.hLogPass, L"");
    // Automatic startup backup (keeps latest 15)
    std::string bkFolder, bkErr;
    g.inv.createBackup(g.backupsDir, bkFolder, bkErr, 15);
    syncChildVisibility();
    toast(L"Welcome, " + W(g.inv.getCurrentUser()->fullName) + L"!");
    refresh();
}

void handleClick(const HitZone& z) {
    std::string err;
    switch (z.kind) {
        case H_LOGIN_SUBMIT: doLoginSubmit(); break;
        case H_NAV_PAGE: goPage(static_cast<Page>(z.param)); break;
        case H_LOGOUT:
            g.inv.logout(); g.loggedIn = false; syncChildVisibility(); refresh(); break;
        case H_AUTOSAVE: {
            auto s = g.inv.getSettings(); s.autoSave = !s.autoSave; g.inv.setSettings(s);
            persistChange(s.autoSave ? L"Auto-save ON" : L"Auto-save OFF", ToastKind::Info); break;
        }
        case H_BACKUP_QUICK: case H_BK_CREATE: doBackup(); break;
        case H_BK_RESTORE: doRestore(); break;
        case H_BK_DEMO: doLoadDemoSuite(); break;
        case H_BK_SAVE: if (g.inv.saveAllData(g.dataFile, err)) { g.isDirty = false; toast(L"All files saved atomically"); refresh(); } break;
        case H_BK_OPEN: {
            wchar_t fp[MAX_PATH]{}; OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=g.hwnd;
            ofn.lpstrFilter=L"Inventory Data (*.dat;*.csv)\0*.dat;*.csv\0All\0*.*\0"; ofn.lpstrFile=fp; ofn.nMaxFile=MAX_PATH; ofn.Flags=OFN_FILEMUSTEXIST;
            if (GetOpenFileNameW(&ofn) && g.inv.loadAllData(U(fp), err)) { g.dataFile = U(fp); g.isDirty = false; toast(L"Loaded data file"); refresh(); }
            break;
        }
        case H_BELL: goPage(Page::Reports); break;
        case H_TOP_ADD: doAddOrEditProduct(false); break;
        case H_SEARCH_CLEAR: g.search.clear(); SetWindowTextW(g.hSearch, L""); refresh(); break;
        // POS
        case H_POS_TAB_CHECKOUT: g.posTab = 0; syncChildVisibility(); refresh(); break;
        case H_POS_TAB_HISTORY:  g.posTab = 1; syncChildVisibility(); refresh(); break;
        case H_POS_ADD_CART:     doAddCart(z.param); break;
        case H_POS_CART_PLUS:    doAddCart(z.param); break;
        case H_POS_CART_MINUS:
            for (auto it = g.cart.begin(); it != g.cart.end(); ++it) if (it->itemCode == z.param) { if (--it->quantity <= 0) g.cart.erase(it); break; }
            InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_POS_CART_REM:
            g.cart.erase(std::remove_if(g.cart.begin(), g.cart.end(), [&](const SaleItem& s){ return s.itemCode == z.param; }), g.cart.end());
            InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_POS_CART_CLEAR:   g.cart.clear(); InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_POS_METHOD:       g.posMethod = static_cast<PaymentMethod>(z.param); InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_POS_TAX_TOGGLE:   g.posApplyTax = !g.posApplyTax; InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_POS_COMPLETE:     doCompleteSale(); break;
        case H_SALE_RCPT_58:     doReceipt(z.param, 58); break;
        case H_SALE_RCPT_80:     doReceipt(z.param, 80); break;
        case H_SALE_INVOICE:     doInvoice(z.param); break;
        case H_SALE_REFUND:
            if (MessageBoxW(g.hwnd, L"Refund and cancel this sale? Stock and credit balances will be restored.",
                            L"Confirm Refund", MB_YESNO | MB_ICONWARNING) == IDYES) {
                if (g.inv.refundSale(z.param, "Customer refund", err)) persistChange(L"Sale refunded & stock restored", ToastKind::Warning);
            } break;
        // Inventory
        case H_INV_FILTER:       g.stockFilter = static_cast<StockFilter>(z.param); g.invPage = 0; refresh(); break;
        case H_INV_CAT: {
            HMENU m = CreatePopupMenu(); AppendMenuW(m, MF_STRING, 1, L"All Categories");
            const auto cats = g.inv.getCategories();
            for (std::size_t i = 0; i < cats.size(); ++i) AppendMenuW(m, MF_STRING, static_cast<UINT>(i + 2), W(cats[i]).c_str());
            POINT pt{}; GetCursorPos(&pt);
            const UINT cmd = static_cast<UINT>(TrackPopupMenu(m, TPM_RETURNCMD, pt.x, pt.y, 0, g.hwnd, nullptr)); DestroyMenu(m);
            if (cmd == 1) { g.catFilter.clear(); g.supFilterId = 0; } else if (cmd >= 2 && cmd - 2 < cats.size()) g.catFilter = cats[cmd - 2];
            g.invPage = 0; refresh(); break;
        }
        case H_INV_SORT: {
            HMENU m = CreatePopupMenu();
            const SortField fs[] = {SortField::Code, SortField::Name, SortField::Category, SortField::Quantity, SortField::Price, SortField::TotalValue};
            const wchar_t* ls[] = {L"Code", L"Name", L"Category", L"Qty", L"Price", L"Value"};
            for (int i = 0; i < 6; ++i) AppendMenuW(m, MF_STRING, i + 1, ls[i]);
            POINT pt{}; GetCursorPos(&pt);
            const UINT cmd = static_cast<UINT>(TrackPopupMenu(m, TPM_RETURNCMD, pt.x, pt.y, 0, g.hwnd, nullptr)); DestroyMenu(m);
            if (cmd >= 1 && cmd <= 6) { g.sortField = fs[cmd - 1]; refresh(); } break;
        }
        case H_INV_DIR:          g.sortAsc = !g.sortAsc; refresh(); break;
        case H_INV_PAGE_PREV:    if (g.invPage > 0) { g.invPage--; InvalidateRect(g.hwnd, nullptr, FALSE); } break;
        case H_INV_PAGE_NEXT:    if ((g.invPage + 1) * kPageSize < static_cast<int>(g.viewItems.size())) { g.invPage++; InvalidateRect(g.hwnd, nullptr, FALSE); } break;
        case H_INV_COUNT:        doStockCountPrompt(); break;
        case H_INV_TRANSFER:     doTransferLocation(z.param); break;
        case H_ROW:              g.selectedCode = z.param; InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_ROW_EDIT:         doAddOrEditProduct(true, z.param); break;
        case H_ROW_MOVE:         doStockMove(z.param); break;
        case H_ROW_BARCODE:      doShowBarcode(z.param); break;
        case H_ROW_SUP_RET:      doReturnToSupplier(z.param); break;
        case H_ROW_DELETE:
            if (MessageBoxW(g.hwnd, L"Delete this product?", L"Confirm Delete", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                g.inv.deleteItem(z.param); persistChange(L"Product deleted", ToastKind::Error);
            } break;
        case H_INV_IMPORT: {
            wchar_t fp[MAX_PATH]{}; OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=g.hwnd;
            ofn.lpstrFilter=L"CSV Files (*.csv;*.dat)\0*.csv;*.dat\0All\0*.*\0"; ofn.lpstrFile=fp; ofn.nMaxFile=MAX_PATH; ofn.Flags=OFN_FILEMUSTEXIST;
            int imp=0, skp=0;
            if (GetOpenFileNameW(&ofn) && g.inv.importProductsCsv(U(fp), imp, skp, err))
                persistChange(L"Imported " + std::to_wstring(imp) + L" (" + std::to_wstring(skp) + L" skipped)");
            break;
        }
        case H_INV_EXPORT: case H_REP_CSV_INV: {
            const std::string path = (fs::path(g.reportsDir) / "inventory-export.csv").string();
            std::ostringstream o; o << "Code,Name,Qty,Price,SKU,Category,Unit,Cost,Batch,Expiry\n";
            for (const auto& it : g.inv.getSortedItems(SortField::Code, true))
                o << it.itemCode << ",\"" << it.itemName << "\"," << it.quantity << ',' << it.price << ",\"" << it.sku << "\",\"" << it.category << "\",\"" << it.unit << "\"," << it.costPrice << ",\"" << it.batchNumber << "\",\"" << it.expiryDate << "\"\n";
            SecurityUtil::writeFileAtomic(path, o.str(), err); toast(L"Saved in data/reports/"); break;
        }
        // Customers
        case H_CUST_TAB:         g.custTab = z.param; refresh(); break;
        case H_CUST_ADD: case H_CUST_EDIT: {
            Customer cu{}; const bool ed = (z.kind == H_CUST_EDIT);
            if (ed) { if (const Customer* ex = g.inv.findCustomerById(z.param)) cu = *ex; else break; }
            FormDlgData d; d.title = ed ? L"Edit Customer" : L"Add Customer"; d.subtitle = L"Duplicate phone/name guard enabled"; d.okLabel = ed ? L"Save" : L"Add";
            d.fields = {{L"FULL NAME *", W(cu.name)}, {L"PHONE (e.g. 0911...)", W(cu.phone)}, {L"ADDRESS", W(cu.address)}, {L"PROMISE DATE (YYYY-MM-DD)", W(cu.promiseDate)}};
            if (!runFormModal(d)) break;
            cu.name=U(d.fields[0].value); cu.phone=U(d.fields[1].value); cu.address=U(d.fields[2].value); cu.promiseDate=U(d.fields[3].value);
            if (const Customer* dup = g.inv.findDuplicateCustomer(cu.name, cu.phone, ed ? cu.id : 0)) {
                if (MessageBoxW(g.hwnd, (L"Possible duplicate found: " + W(dup->name) + L" (" + W(dup->phone) + L"). Create anyway?").c_str(),
                                L"Duplicate Guard", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) break;
            }
            int nid=0;
            if (ed ? g.inv.updateCustomer(cu, err) : g.inv.addCustomer(cu, nid, err)) persistChange(ed ? L"Customer updated" : L"Customer added");
            else MessageBoxW(g.hwnd, W(err).c_str(), L"Customer Error", MB_OK | MB_ICONERROR);
            break;
        }
        case H_CUST_CREDIT: {
            FormDlgData d; d.title = L"Record Credit Sale"; d.subtitle = L"Adds to customer receivable"; d.okLabel = L"Add Credit";
            d.fields = {{L"AMOUNT (" + W(g.inv.getSettings().currency) + L")", L"0.00"}, {L"PROMISE DATE (YYYY-MM-DD)", L""}, {L"NOTE / REF", L""}};
            if (!runFormModal(d)) break;
            if (g.inv.recordCustomerCredit(z.param, parseCents(d.fields[0].value), U(d.fields[1].value), U(d.fields[2].value), err))
                persistChange(L"Credit recorded");
            else MessageBoxW(g.hwnd, W(err).c_str(), L"Error", MB_OK | MB_ICONERROR);
            break;
        }
        case H_CUST_REPAY: {
            const Customer* cu = g.inv.findCustomerById(z.param); if (!cu) break;
            FormDlgData d; d.title = L"Receive Repayment"; d.subtitle = W(cu->name) + L" \u2022 Due: " + money(cu->debtCents); d.okLabel = L"Record Pay";
            d.fields = {{L"AMOUNT PAID", W(MoneyCents::formatPlain(cu->debtCents))}, {L"METHOD (Cash/Telebirr/CBE Birr)", L"Cash"}, {L"NOTE", L""}};
            if (!runFormModal(d)) break;
            MoneyCents::PaymentSplit sp;
            if (g.inv.recordCustomerRepayment(z.param, parseCents(d.fields[0].value), U(d.fields[1].value), U(d.fields[2].value), sp, err))
                persistChange(L"Paid " + money(sp.appliedCents) + (sp.changeToReturnCents > 0 ? (L" \u2022 Return change: " + money(sp.changeToReturnCents)) : L""));
            else MessageBoxW(g.hwnd, W(err).c_str(), L"Error", MB_OK | MB_ICONERROR);
            break;
        }
        case H_CUST_HISTORY: {
            const Customer* cu = g.inv.findCustomerById(z.param); if (!cu) break;
            std::ostringstream oss; oss << "Customer: " << cu->name << "\nCurrent Debt: " << MoneyCents::formatWithCurrency(g.inv.getSettings().currency, cu->debtCents) << "\n\n";
            for (const auto& ce : g.inv.getCreditHistoryForCustomer(z.param))
                oss << ce.timestamp << " | " << (ce.type == CreditEntryType::CreditSale ? "+" : "-") << MoneyCents::formatPlain(ce.amountCents) << " | " << ce.reference << (ce.isVoided ? " [VOID]" : "") << "\n";
            MessageBoxW(g.hwnd, W(oss.str()).c_str(), L"Customer Purchase & Credit History", MB_OK | MB_ICONINFORMATION); break;
        }
        case H_CUST_ARCHIVE: {
            const Customer* cu = g.inv.findCustomerById(z.param); if (!cu) break;
            if (g.inv.setCustomerArchived(z.param, !cu->isArchived, err)) persistChange(cu->isArchived ? L"Customer restored" : L"Customer archived");
            else MessageBoxW(g.hwnd, W(err).c_str(), L"Blocked", MB_OK | MB_ICONWARNING); break;
        }
        // Suppliers
        case H_SUP_ADD: case H_SUP_EDIT: {
            Supplier s{}; const bool ed = (z.kind == H_SUP_EDIT);
            if (ed) { if (const Supplier* ex = g.inv.findSupplierById(z.param)) s = *ex; else break; }
            FormDlgData d; d.title = ed ? L"Edit Supplier" : L"Add Supplier"; d.subtitle = L"Vendor & regional wholesale hub"; d.okLabel = ed ? L"Save" : L"Add";
            d.fields = {{L"NAME *", W(s.name)}, {L"CONTACT", W(s.contactPerson)}, {L"PHONE", W(s.phone)}, {L"HUB (Merkato/Harar/Dire Dawa)", W(s.hub)}};
            if (!runFormModal(d)) break;
            s.name=U(d.fields[0].value); s.contactPerson=U(d.fields[1].value); s.phone=U(d.fields[2].value); s.hub=U(d.fields[3].value);
            int nid=0; if (ed ? g.inv.updateSupplier(s, err) : g.inv.addSupplier(s, nid, err)) persistChange(ed ? L"Supplier updated" : L"Supplier added");
            break;
        }
        case H_SUP_DEL: if (MessageBoxW(g.hwnd, L"Delete supplier?", L"Confirm", MB_YESNO) == IDYES) { g.inv.deleteSupplier(z.param, err); persistChange(L"Supplier deleted", ToastKind::Error); } break;
        case H_SUP_FILTER: g.supFilterId = z.param; g.catFilter.clear(); goPage(Page::Inventory); break;
        // POs
        case H_PO_AUTO: { const int n = g.inv.autoCreateReorderPOs(err); persistChange(L"Created " + std::to_wstring(n) + L" auto-reorder PO(s)"); break; }
        case H_PO_NEW: {
            if (g.inv.isEmpty()) break;
            const auto allItems = g.inv.getAllItems();
            const InventoryItem first = allItems[0];
            FormDlgData d; d.title = L"New Purchase Order"; d.subtitle = L"Add item code, qty & unit cost"; d.okLabel = L"Create PO";
            d.fields = {{L"ITEM CODE", std::to_wstring(first.itemCode), true}, {L"ORDER QTY", L"10", true}, {L"UNIT COST", fmtD(first.costPrice > 0 ? first.costPrice : first.price)}, {L"NOTE", L""}};
            if (!runFormModal(d)) break;
            int code=0, qty=0, pid=0; double cost=0; parseInt(d.fields[0].value, code); parseInt(d.fields[1].value, qty); parseDbl(d.fields[2].value, cost);
            const auto* pr = g.inv.findByCode(code);
            if (!pr) { MessageBoxW(g.hwnd, L"Product code not found.", L"Error", MB_OK | MB_ICONERROR); break; }
            if (g.inv.createPurchaseOrder(pr->supplierId, {{code, pr->itemName, qty, 0, cost}}, U(d.fields[3].value), pid, err)) persistChange(L"Purchase order created");
            break;
        }
        case H_PO_RECV_PART: {
            const auto* po = g.inv.findPurchaseOrderById(z.param); if (!po || po->items.empty()) break;
            const auto& li = po->items[0];
            FormDlgData d; d.title = L"Partial PO Receive \u2022 " + W(po->orderNumber); d.subtitle = L"Receive remaining units per item code"; d.okLabel = L"Receive";
            d.fields = {{L"ITEM CODE", std::to_wstring(li.itemCode), true}, {L"RECEIVE QTY", std::to_wstring(std::max(1, li.orderedQty - li.receivedQty)), true}};
            if (!runFormModal(d)) break;
            int code=0, rq=0; parseInt(d.fields[0].value, code); parseInt(d.fields[1].value, rq);
            if (g.inv.receivePurchaseOrderItem(z.param, code, rq, "Partial delivery", err)) persistChange(L"Partial delivery received!");
            else MessageBoxW(g.hwnd, W(err).c_str(), L"Receive Error", MB_OK | MB_ICONERROR);
            break;
        }
        case H_PO_RECV_ALL: if (g.inv.receiveAllPendingPurchaseOrder(z.param, err)) persistChange(L"PO received & stock updated!"); break;
        case H_PO_CANCEL:   if (g.inv.cancelPurchaseOrder(z.param, err)) persistChange(L"PO cancelled", ToastKind::Warning); break;
        case H_PO_COPY_SMS: if (const auto* po = g.inv.findPurchaseOrderById(z.param)) { copyClipboard(Inventory::formatPoOrderSms(*po, g.inv.getSettings().businessName, g.inv.getSupplierName(po->supplierId))); toast(L"Copied order SMS to clipboard!", ToastKind::Info); } break;
        // Finance
        case H_FIN_PERIOD: g.finDays = z.param; InvalidateRect(g.hwnd, nullptr, FALSE); break;
        case H_FIN_ADD_EXP: {
            FormDlgData d; d.title = L"Add Operating Expense"; d.subtitle = L"Category: 0=Rent 1=Transport 2=Utilities 3=Salaries 4=Maint 5=Other"; d.okLabel = L"Save";
            d.fields = {{L"CATEGORY (0-5)", L"1", true}, {L"AMOUNT", L"0.00"}, {L"METHOD (Cash/Bank)", L"Cash"}, {L"NOTE", L""}};
            if (!runFormModal(d)) break;
            int cat=5; parseInt(d.fields[0].value, cat); const auto amt = parseCents(d.fields[1].value);
            if (g.inv.isCashBufferLow(amt)) {
                if (MessageBoxW(g.hwnd, L"Warning: This expense leaves less than 20% emergency cash buffer today. Continue?",
                                L"20% Cash Buffer Warning", MB_YESNO | MB_ICONWARNING) != IDYES) break;
            }
            if (g.inv.addExpense(static_cast<ExpenseCategory>(std::clamp(cat, 0, 5)), amt, U(d.fields[2].value), U(d.fields[3].value), err))
                persistChange(L"Expense recorded");
            break;
        }
        case H_FIN_VOID_EXP: {
            bool isV = false; for (const auto& e : g.inv.getExpenses()) if (e.id == z.param) isV = e.isVoided;
            g.inv.voidExpense(z.param, !isV, err); persistChange(isV ? L"Expense restored" : L"Expense voided", ToastKind::Info); break;
        }
        case H_FIN_REG_OPEN: {
            FormDlgData d; d.title = L"Open Cash Register"; d.subtitle = L"Enter starting cash in drawer"; d.okLabel = L"Open";
            d.fields = {{L"OPENING BALANCE", L"0.00"}, {L"NOTE", L"Morning shift"}};
            if (runFormModal(d) && g.inv.openCashRegister(parseCents(d.fields[0].value), U(d.fields[1].value), err)) persistChange(L"Register opened"); break;
        }
        case H_FIN_REG_IN: case H_FIN_REG_OUT: {
            const bool isIn = z.kind == H_FIN_REG_IN;
            FormDlgData d; d.title = isIn ? L"Register Cash In" : L"Register Cash Out"; d.subtitle = L"Manual drawer movement"; d.okLabel = L"Save";
            d.fields = {{L"AMOUNT", L"0.00"}, {L"REASON", L""}};
            if (runFormModal(d) && g.inv.recordRegisterCashMove(isIn, parseCents(d.fields[0].value), U(d.fields[1].value), err)) persistChange(isIn ? L"Cash in recorded" : L"Cash out recorded"); break;
        }
        case H_FIN_REG_CLOSE: {
            const auto exp = g.inv.getExpectedRegisterCashCents();
            FormDlgData d; d.title = L"Close & Reconcile Register"; d.subtitle = L"Expected cash: " + money(exp); d.okLabel = L"Close Shift";
            d.fields = {{L"COUNTED CASH", W(MoneyCents::formatPlain(exp))}, {L"NOTE", L"End of day"}};
            if (!runFormModal(d)) break;
            MoneyCents::Cents e2=0, var=0;
            if (g.inv.closeCashRegister(parseCents(d.fields[0].value), U(d.fields[1].value), e2, var, err))
                persistChange(L"Register closed! Variance: " + money(var), var == 0 ? ToastKind::Success : ToastKind::Warning);
            break;
        }
        case H_FIN_PRINT: case H_REP_FIN_DAY: {
            const std::string p = (fs::path(g.reportsDir) / "financial-daily.html").string(); openReportFile(p, ReportsAndBarcode::generateFinancialReportHtml(g.inv, 1, p, err), err, L"Opened daily financial report"); break;
        }
        case H_REP_FIN_WK: { const std::string p = (fs::path(g.reportsDir) / "financial-weekly.html").string(); openReportFile(p, ReportsAndBarcode::generateFinancialReportHtml(g.inv, 7, p, err), err, L"Opened weekly financial report"); break; }
        case H_REP_FIN_MO: { const std::string p = (fs::path(g.reportsDir) / "financial-monthly.html").string(); openReportFile(p, ReportsAndBarcode::generateFinancialReportHtml(g.inv, 30, p, err), err, L"Opened monthly financial report"); break; }
        case H_REP_INV_PDF: { const std::string p = (fs::path(g.reportsDir) / "inventory-report.html").string(); openReportFile(p, ReportsAndBarcode::generatePrintableReportHtml(g.inv, p, err), err, L"Opened printable inventory report"); break; }
        case H_REP_CSV_LOW: {
            const std::string p = (fs::path(g.reportsDir) / "low-stock-report.csv").string();
            std::ostringstream o; o << "SKU,Name,Qty,Min\n";
            for (const auto& it : g.inv.getLowStockItems()) o << '"' << it.sku << "\",\"" << it.itemName << "\"," << it.quantity << ',' << it.minStockLevel << '\n';
            SecurityUtil::writeFileAtomic(p, o.str(), err); toast(L"Saved low-stock-report.csv"); break;
        }
        case H_REP_CSV_TX: {
            const std::string p = (fs::path(g.reportsDir) / "transactions-export.csv").string();
            g.inv.exportTransactionsCsv(p, err); toast(L"Saved transactions-export.csv"); break;
        }
        // Admin
        case H_ADM_TAB: g.adminTab = z.param; syncChildVisibility(); refresh(); break;
        case H_SET_SAVE: {
            AppSettings s = g.inv.getSettings();
            s.businessName = U(getTxt(g.hSetBiz)); s.businessAddress = U(getTxt(g.hSetAddr));
            s.businessPhone = U(getTxt(g.hSetPhone)); s.currency = U(getTxt(g.hSetCur));
            parseDbl(getTxt(g.hSetTax), s.taxRatePct); parseInt(getTxt(g.hSetMin), s.defaultMinStock);
            parseInt(getTxt(g.hSetReord), s.defaultReorderTarget); s.monthlyFixedCostCents = parseCents(getTxt(g.hSetFixed));
            g.inv.setSettings(s); persistChange(L"Settings saved!"); break;
        }
        case H_USR_ADD: {
            FormDlgData d; d.title = L"Add User Account"; d.subtitle = L"Role: 0=Admin  1=Manager  2=Cashier"; d.okLabel = L"Create";
            d.fields = {{L"USERNAME", L""}, {L"FULL NAME", L""}, {L"PASSWORD", L"", false, false, true}, {L"ROLE (0-2)", L"2", true}};
            if (!runFormModal(d)) break;
            int rl = 2; parseInt(d.fields[3].value, rl);
            if (g.inv.addUser(U(d.fields[0].value), U(d.fields[1].value), U(d.fields[2].value), static_cast<UserRole>(std::clamp(rl, 0, 2)), err))
                persistChange(L"User created");
            else MessageBoxW(g.hwnd, W(err).c_str(), L"User Error", MB_OK | MB_ICONERROR);
            break;
        }
        case H_USR_RESET: {
            FormDlgData d; d.title = L"Reset Password"; d.subtitle = L"Salted SHA-256 hash"; d.okLabel = L"Update";
            d.fields = {{L"NEW PASSWORD", L"", false, false, true}};
            if (runFormModal(d) && g.inv.resetUserPassword(z.param, U(d.fields[0].value), err)) persistChange(L"Password reset"); break;
        }
        case H_USR_TOGGLE: {
            bool act = true; for (const auto& u : g.inv.getUsers()) if (u.id == z.param) act = u.active;
            if (g.inv.setUserActive(z.param, !act, err)) persistChange(act ? L"User disabled" : L"User enabled", ToastKind::Info);
            else MessageBoxW(g.hwnd, W(err).c_str(), L"Error", MB_OK | MB_ICONERROR); break;
        }
        default: break;
    }
}

WNDPROC g_origSearch = nullptr, g_origPass = nullptr;
LRESULT CALLBACK SearchProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        const std::string q = U(trimW(g.search));
        if (const InventoryItem* ex = g.inv.findByBarcodeOrSku(q)) {
            if (g.page == Page::POS && g.posTab == 0) { doAddCart(ex->itemCode); SetWindowTextW(h, L""); toast(L"Added to cart: " + W(ex->itemName)); }
            else { g.selectedCode = ex->itemCode; g.stockFilter = StockFilter::All; goPage(Page::Inventory); toast(L"Scanned: " + W(ex->itemName), ToastKind::Info); }
        }
        return 0;
    }
    return CallWindowProcW(g_origSearch, h, m, w, l);
}
LRESULT CALLBACK PassProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { doLoginSubmit(); return 0; }
    return CallWindowProcW(g_origPass, h, m, w, l);
}

LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g.hwnd = hwnd;
            HDC hdc = GetDC(hwnd); g.dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSY) : 96; if (hdc) ReleaseDC(hwnd, hdc);
            g.hFontIn = CreateFontW(-MulDiv(10, g.dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            g.hBrWhite = CreateSolidBrush(kRefWhite); g.hBrBg = CreateSolidBrush(kRefBgApp); g.hBrSoft = CreateSolidBrush(RGB(241, 245, 249));
            HINSTANCE hi = GetModuleHandleW(nullptr);
            auto mk = [&](int id, DWORD extra = 0) {
                HWND h = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | extra, 0, 0, 100, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hi, nullptr);
                SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g.hFontIn), TRUE); return h;
            };
            g.hLogUser = mk(IDC_LOGIN_USER); SetWindowTextW(g.hLogUser, L"admin");
            g.hLogPass = mk(IDC_LOGIN_PASS, ES_PASSWORD);
            g_origPass = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g.hLogPass, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(PassProc)));
            g.hSearch = mk(IDC_SEARCH); SendMessageW(g.hSearch, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Search or scan barcode... (Ctrl+F)"));
            g_origSearch = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g.hSearch, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(SearchProc)));
            g.hPosDisc = mk(IDC_POS_DISC); SetWindowTextW(g.hPosDisc, L"0");
            g.hPosTender = mk(IDC_POS_TENDER); SetWindowTextW(g.hPosTender, L"0");
            g.hPosCust = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 100, 200, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_POS_CUST)), hi, nullptr);
            SendMessageW(g.hPosCust, WM_SETFONT, reinterpret_cast<WPARAM>(g.hFontIn), TRUE);
            g.hSetBiz = mk(IDC_SET_BIZ); g.hSetAddr = mk(IDC_SET_ADDR); g.hSetPhone = mk(IDC_SET_PHONE); g.hSetCur = mk(IDC_SET_CUR);
            g.hSetTax = mk(IDC_SET_TAX); g.hSetMin = mk(IDC_SET_MIN); g.hSetReord = mk(IDC_SET_REORD); g.hSetFixed = mk(IDC_SET_FIXED);

            initDataDirectories();
            std::string err; g.inv.loadAllData(g.dataFile, err);
            maybePreUpgradeBackup();
            syncChildVisibility(); refresh();
            SetFocus(g.hLogPass);
            return 0;
        }
        case WM_SIZE: InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_GETMINMAXINFO: { auto* m = reinterpret_cast<MINMAXINFO*>(lp); m->ptMinTrackSize.x = SI(1120); m->ptMinTrackSize.y = SI(700); return 0; }
        case WM_PAINT: {
            PAINTSTRUCT ps{}; HDC hdc = BeginPaint(hwnd, &ps); RECT rc{}; GetClientRect(hwnd, &rc);
            if (rc.right > 0 && rc.bottom > 0) renderFrame(hdc, rc.right, rc.bottom);
            EndPaint(hwnd, &ps); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            const bool bgApp = reinterpret_cast<HWND>(lp) == g.hSearch;
            SetBkColor(hdc, bgApp ? kRefBgApp : kRefWhite); SetTextColor(hdc, kRefText);
            return reinterpret_cast<LRESULT>(bgApp ? g.hBrBg : g.hBrWhite);
        }
        case WM_MOUSEMOVE: {
            const int prev = g.hoverIdx;
            g.hoverIdx = findHit(static_cast<float>(static_cast<short>(LOWORD(lp))), static_cast<float>(static_cast<short>(HIWORD(lp))));
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0}; TrackMouseEvent(&tme);
            if (g.hoverIdx != prev) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSELEAVE: if (g.hoverIdx != -1) { g.hoverIdx = -1; InvalidateRect(hwnd, nullptr, FALSE); } return 0;
        case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT && g.hoverIdx >= 0) { SetCursor(LoadCursorW(nullptr, IDC_HAND)); return TRUE; } break;
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            const int idx = findHit(static_cast<float>(static_cast<short>(LOWORD(lp))), static_cast<float>(static_cast<short>(HIWORD(lp))));
            if (idx >= 0) handleClick(g.hits[static_cast<std::size_t>(idx)]);
            return 0;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (id == IDC_SEARCH && code == EN_CHANGE) { g.search = getTxt(g.hSearch); g.invPage = 0; refresh(); return 0; }
            if ((id == IDC_POS_DISC || id == IDC_POS_TENDER) && code == EN_CHANGE) { InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (g.loggedIn) {
                switch (id) {
                    case ACC_ADD: doAddOrEditProduct(false); return 0;
                    case ACC_SAVE: { std::string err; if (g.inv.saveAllData(g.dataFile, err)) { g.isDirty = false; toast(L"Saved!"); refresh(); } return 0; }
                    case ACC_SEARCH: SetFocus(g.hSearch); return 0;
                    case ACC_BACKUP: doBackup(); return 0;
                    case ACC_POS: goPage(Page::POS); return 0;
                    case ACC_ESC: if (!g.search.empty()) { g.search.clear(); SetWindowTextW(g.hSearch, L""); refresh(); } return 0;
                }
            }
            break;
        }
        case WM_TIMER: if (wp == kToastTimerId) { KillTimer(hwnd, kToastTimerId); g.toastOn = false; InvalidateRect(hwnd, nullptr, FALSE); } return 0;
        case WM_CLOSE:
            if (g.isDirty) {
                const int a = MessageBoxW(hwnd, L"Save changes before closing?", L"Unsaved Changes", MB_YESNOCANCEL | MB_ICONWARNING);
                if (a == IDCANCEL) return 0;
                if (a == IDYES) { std::string e; g.inv.saveAllData(g.dataFile, e); }
            }
            DestroyWindow(hwnd); return 0;
        case WM_DESTROY:
            if (g.hFontIn) DeleteObject(g.hFontIn);
            if (g.hBrWhite) DeleteObject(g.hBrWhite);
            if (g.hBrBg) DeleteObject(g.hBrBg);
            if (g.hBrSoft) DeleteObject(g.hBrSoft);
            PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int show) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES}; InitCommonControlsEx(&icc);
    ULONG_PTR gt = 0; Gdiplus::GdiplusStartupInput gi;
    if (Gdiplus::GdiplusStartup(&gt, &gi, nullptr) != Gdiplus::Ok) return 1;

    WNDCLASSEXW mw{}; mw.cbSize=sizeof(mw); mw.style=CS_HREDRAW|CS_VREDRAW; mw.lpfnWndProc=MainProc; mw.hInstance=hi;
    mw.hIcon=LoadIconW(hi, MAKEINTRESOURCEW(1)); mw.hIconSm=LoadIconW(hi, MAKEINTRESOURCEW(1));
    mw.hCursor=LoadCursorW(nullptr, IDC_ARROW); mw.lpszClassName=kMainCls;
    RegisterClassExW(&mw);

    WNDCLASSEXW dw{}; dw.cbSize=sizeof(dw); dw.lpfnWndProc=GenericFormProc; dw.hInstance=hi;
    dw.hCursor=LoadCursorW(nullptr, IDC_ARROW); dw.lpszClassName=kDlgCls;
    RegisterClassExW(&dw);

    HDC hdc = GetDC(nullptr); const int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSY) : 96; if (hdc) ReleaseDC(nullptr, hdc);
    HWND hwnd = CreateWindowExW(0, kMainCls, L"Invento Store \u2022 Inventory & POS Suite", WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(1300, dpi, 96), MulDiv(790, dpi, 96), nullptr, nullptr, hi, nullptr);
    ShowWindow(hwnd, show); UpdateWindow(hwnd);

    ACCEL ac[] = {{FCONTROL|FVIRTKEY,'N',ACC_ADD},{FCONTROL|FVIRTKEY,'S',ACC_SAVE},{FCONTROL|FVIRTKEY,'F',ACC_SEARCH},
                  {FCONTROL|FVIRTKEY,'B',ACC_BACKUP},{FCONTROL|FVIRTKEY,'K',ACC_POS},{FVIRTKEY,VK_ESCAPE,ACC_ESC}};
    HACCEL ha = CreateAcceleratorTableW(ac, static_cast<int>(sizeof(ac)/sizeof(ac[0])));
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!TranslateAcceleratorW(hwnd, ha, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    DestroyAcceleratorTable(ha); Gdiplus::GdiplusShutdown(gt);
    return static_cast<int>(msg.wParam);
}
