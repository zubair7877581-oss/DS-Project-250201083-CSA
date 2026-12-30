#define NOMINMAX
#include <windows.h>
#include <commctrl.h>

#include "avl_tree_index.h"
#include "benchmark.h"
#include "common.h"
#include "dataset_io.h"
#include "skip_list_index.h"
#include "sorted_array_index.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// Control IDs
enum ControlID {
    ID_EDIT_PRICE = 101,
    ID_EDIT_QTY,
    ID_EDIT_LOW,
    ID_EDIT_HIGH,
    ID_BTN_ADD,
    ID_BTN_CANCEL,
    ID_BTN_LOOKUP,
    ID_BTN_RANGE,
    ID_BTN_BEST,
    ID_BTN_SAMPLE,
    ID_BTN_CLEAR,
    ID_COMBO_PATTERN,
    ID_COMBO_N,
    ID_BTN_RUN_ONE,
    ID_BTN_RUN_ALL,
    ID_EDIT_STATUS,
    ID_EDIT_LOG
};

// Global state
static SortedArrayIndex g_arr;
static AVLTreeIndex     g_avl;
static SkipListIndex    g_skip;

static HWND g_hPrice = nullptr, g_hQty = nullptr;
static HWND g_hLow = nullptr, g_hHigh = nullptr;
static HWND g_hPattern = nullptr, g_hN = nullptr;
static HWND g_hStatus = nullptr, g_hLog = nullptr;

static HFONT g_fontUI = nullptr;
static HFONT g_fontBold = nullptr;
static HFONT g_fontTitle = nullptr;
static HFONT g_fontMono = nullptr;
static HBRUSH g_bgBrush = nullptr;

// Live chart data (updated after each benchmark run)
static bool   g_hasChart = false;
static double g_chartVals[3] = {0.0, 0.0, 0.0}; // SortedArray, AVLTree, SkipList
static string g_chartSubtitle = "Run a benchmark to render live Mixed 20k Ops comparison (ms)";

// Chart rectangle in client coordinates
static const RECT CHART_RECT = {462, 412, 1046, 650};

static string getEditText(HWND hEdit) {
    int len = GetWindowTextLengthA(hEdit);
    if (len <= 0) return "";
    string buf(len + 1, '\0');
    GetWindowTextA(hEdit, &buf[0], len + 1);
    buf.resize(len);
    return buf;
}

static bool parseInt64(HWND hEdit, int64_t& outVal) {
    string s = getEditText(hEdit);
    if (s.empty()) return false;
    try {
        size_t pos = 0;
        outVal = stoll(s, &pos);
        return pos == s.size();
    } catch (...) {
        return false;
    }
}

static void appendLog(const string& msg) {
    string line = msg + "\r\n";
    int len = GetWindowTextLengthA(g_hLog);
    SendMessageA(g_hLog, EM_SETSEL, static_cast<WPARAM>(len), static_cast<LPARAM>(len));
    SendMessageA(g_hLog, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(line.c_str()));
}

static void setLog(const string& msg) {
    SetWindowTextA(g_hLog, msg.c_str());
}

static void refreshStatus() {
    ostringstream oss;
    int64_t bp = 0, bv = 0, mp = 0, mv = 0;

    oss << "SortedArray : levels=" << g_arr.levelCount()
        << "  mem=" << g_arr.memoryUsageBytes() << " B";
    if (g_arr.getBestPrice(bp, bv)) oss << "  bestAsk=" << bp;
    if (g_arr.getMaxPrice(mp, mv))  oss << "  max=" << mp;
    oss << "\r\n";

    oss << "AVLTree     : levels=" << g_avl.levelCount()
        << "  mem=" << g_avl.memoryUsageBytes() << " B"
        << "  height=" << g_avl.height();
    if (g_avl.getBestPrice(bp, bv)) oss << "  bestAsk=" << bp;
    oss << "\r\n";

    oss << "SkipList    : levels=" << g_skip.levelCount()
        << "  mem=" << g_skip.memoryUsageBytes() << " B"
        << "  maxLvl=" << g_skip.maxActiveLevel();
    if (g_skip.getBestPrice(bp, bv)) oss << "  bestAsk=" << bp;

    SetWindowTextA(g_hStatus, oss.str().c_str());
}

static string formatResultRowCRLF(const BenchmarkResult& r) {
    ostringstream oss;
    oss << left << setw(11) << r.pattern
        << right << setw(7) << r.n
        << "  " << left << setw(12) << r.dsName
        << right << setw(7) << r.uniqueLevelsAfterLoad
        << fixed << setprecision(2)
        << setw(9) << r.loadMs
        << setw(8) << r.addOpsMs
        << setw(8) << r.cancelOpsMs
        << setw(8) << r.lookupOpsMs
        << setw(8) << r.rangeOpsMs
        << setw(9) << r.mixed20kMs
        << setprecision(3)
        << setw(8) << r.peakMemoryMB << "\r\n";
    return oss.str();
}

static string formatTableHeaderCRLF() {
    ostringstream oss;
    oss << left << setw(11) << "Pattern"
        << right << setw(7) << "N"
        << "  " << left << setw(12) << "Structure"
        << right << setw(7) << "Lvls"
        << setw(9) << "Load(ms)"
        << setw(8) << "Add"
        << setw(8) << "Cancel"
        << setw(8) << "Lookup"
        << setw(8) << "Range"
        << setw(9) << "Mix20k"
        << setw(8) << "Mem(MB)" << "\r\n"
        << string(95, '-') << "\r\n";
    return oss.str();
}

static void drawHeader(HDC hdc, int clientW) {
    RECT hdr = {0, 0, clientW, 64};
    HBRUSH navy = CreateSolidBrush(RGB(11, 44, 94));
    FillRect(hdc, &hdr, navy);
    DeleteObject(navy);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    SelectObject(hdc, g_fontTitle);
    RECT tRect = {18, 10, clientW - 18, 38};
    DrawTextA(hdc, "Limit Order Book Price Level Index  —  Live GUI", -1, &tRect, DT_LEFT | DT_SINGLELINE);

    SetTextColor(hdc, RGB(219, 234, 254));
    SelectObject(hdc, g_fontUI);
    RECT sRect = {18, 36, clientW - 18, 56};
    DrawTextA(hdc, "Sorted Array vs. AVL Tree vs. Probabilistic Skip List  |  From-Scratch C++17 (IST 209111)", -1, &sRect, DT_LEFT | DT_SINGLELINE);
}

static void drawBarChart(HDC hdc) {
    // Card background
    HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
    HPEN border = CreatePen(PS_SOLID, 1, RGB(203, 213, 225));
    SelectObject(hdc, white);
    SelectObject(hdc, border);
    RoundRect(hdc, CHART_RECT.left, CHART_RECT.top, CHART_RECT.right, CHART_RECT.bottom, 8, 8);
    DeleteObject(white);
    DeleteObject(border);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_fontBold);
    SetTextColor(hdc, RGB(15, 23, 42));
    RECT titleRect = {CHART_RECT.left + 12, CHART_RECT.top + 8, CHART_RECT.right - 12, CHART_RECT.top + 28};
    DrawTextA(hdc, "Live Benchmark Chart: Mixed 20,000 Ops (ms)  —  Lower is Better", -1, &titleRect, DT_CENTER | DT_SINGLELINE);

    SelectObject(hdc, g_fontUI);
    SetTextColor(hdc, RGB(71, 85, 105));
    RECT subRect = {CHART_RECT.left + 12, CHART_RECT.top + 26, CHART_RECT.right - 12, CHART_RECT.top + 44};
    DrawTextA(hdc, g_chartSubtitle.c_str(), -1, &subRect, DT_CENTER | DT_SINGLELINE);

    int plotL = CHART_RECT.left + 64;
    int plotR = CHART_RECT.right - 26;
    int plotT = CHART_RECT.top + 56;
    int plotB = CHART_RECT.bottom - 38;
    int plotW = plotR - plotL;
    int plotH = plotB - plotT;

    if (!g_hasChart) {
        SelectObject(hdc, g_fontUI);
        SetTextColor(hdc, RGB(100, 116, 139));
        RECT emptyRect = {plotL, plotT, plotR, plotB};
        DrawTextA(hdc, "Click 'Run Selected Benchmark' or 'Run Full Suite -> CSV' to plot results.", -1, &emptyRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }

    double maxVal = std::max({g_chartVals[0], g_chartVals[1], g_chartVals[2], 1.0});
    double yMax = maxVal * 1.18;

    // Horizontal gridlines
    HPEN gridPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
    HPEN axisPen = CreatePen(PS_SOLID, 1, RGB(100, 116, 139));
    SelectObject(hdc, g_fontUI);
    SetTextColor(hdc, RGB(71, 85, 105));

    for (int i = 0; i <= 4; ++i) {
        double frac = i / 4.0;
        int y = plotB - static_cast<int>(frac * plotH);
        SelectObject(hdc, (i == 0) ? axisPen : gridPen);
        MoveToEx(hdc, plotL, y, nullptr);
        LineTo(hdc, plotR, y);

        ostringstream lbl;
        lbl << fixed << setprecision(1) << (yMax * frac);
        RECT lr = {CHART_RECT.left + 4, y - 8, plotL - 8, y + 8};
        DrawTextA(hdc, lbl.str().c_str(), -1, &lr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    SelectObject(hdc, axisPen);
    MoveToEx(hdc, plotL, plotT, nullptr);
    LineTo(hdc, plotL, plotB);
    DeleteObject(gridPen);
    DeleteObject(axisPen);

    // Bars
    const char* names[3] = {"Sorted Array", "AVL Tree", "Skip List"};
    COLORREF cols[3] = {
        RGB(220, 38, 38),  // Red
        RGB(37, 99, 235),  // Blue
        RGB(5, 150, 105)   // Green
    };

    int slotW = plotW / 3;
    int barW = std::min(88, slotW - 44);

    for (int i = 0; i < 3; ++i) {
        int cx = plotL + i * slotW + slotW / 2;
        int x1 = cx - barW / 2;
        int x2 = cx + barW / 2;
        int bh = static_cast<int>((g_chartVals[i] / yMax) * plotH);
        if (bh < 2 && g_chartVals[i] > 0.0) bh = 2;
        int y1 = plotB - bh;

        RECT br = {x1, y1, x2, plotB};
        HBRUSH brush = CreateSolidBrush(cols[i]);
        FillRect(hdc, &br, brush);
        DeleteObject(brush);

        // Value label above bar
        ostringstream valStr;
        valStr << fixed << setprecision(2) << g_chartVals[i] << " ms";
        SelectObject(hdc, g_fontBold);
        SetTextColor(hdc, RGB(15, 23, 42));
        RECT vr = {cx - 56, y1 - 20, cx + 56, y1 - 2};
        DrawTextA(hdc, valStr.str().c_str(), -1, &vr, DT_CENTER | DT_SINGLELINE);

        // Category label below axis
        SelectObject(hdc, g_fontBold);
        SetTextColor(hdc, RGB(30, 41, 59));
        RECT nr = {cx - 60, plotB + 8, cx + 60, plotB + 28};
        DrawTextA(hdc, names[i], -1, &nr, DT_CENTER | DT_SINGLELINE);
    }
}

static void handleRunSelected(HWND hwnd) {
    char patBuf[64] = {0};
    char nBuf[32] = {0};
    GetWindowTextA(g_hPattern, patBuf, sizeof(patBuf));
    GetWindowTextA(g_hN, nBuf, sizeof(nBuf));
    string pattern = patBuf;
    size_t n = static_cast<size_t>(stoull(nBuf));

    setLog("Running benchmark for pattern='" + pattern + "', N=" + to_string(n) + " ... Please wait.\r\n");
    UpdateWindow(hwnd);
    SetCursor(LoadCursor(nullptr, IDC_WAIT));

    vector<BenchmarkResult> batch = runSingleScenario("data", pattern, n);
    SetCursor(LoadCursor(nullptr, IDC_ARROW));

    if (batch.size() != 3) {
        setLog("Error: Could not load data/orders_" + pattern + "_100k.csv or ops file.\r\nMake sure lob_gui.exe is run from the project root folder.");
        return;
    }

    bool parityOk = (batch[0].checksum == batch[1].checksum &&
                     batch[1].checksum == batch[2].checksum &&
                     batch[0].finalLevels == batch[1].finalLevels &&
                     batch[1].finalLevels == batch[2].finalLevels);

    string out = formatTableHeaderCRLF();
    for (size_t i = 0; i < batch.size(); ++i) {
        out += formatResultRowCRLF(batch[i]);
    }
    out += "\r\n3-Way Parity Check: " + string(parityOk ? "PASSED (all outputs match identically)" : "MISMATCH!") + "\r\n";

    // Highlight winner
    size_t bestIdx = 0;
    for (size_t i = 1; i < 3; ++i) {
        if (batch[i].mixed20kMs < batch[bestIdx].mixed20kMs) bestIdx = i;
    }
    out += "Fastest Mixed 20k : " + batch[bestIdx].dsName + "\r\n";
    setLog(out);

    for (int i = 0; i < 3; ++i) g_chartVals[i] = batch[i].mixed20kMs;
    g_chartSubtitle = pattern + "  |  N = " + to_string(n) +
                      "  |  Levels (P) = " + to_string(batch[0].uniqueLevelsAfterLoad) +
                      "  |  Parity: " + (parityOk ? "OK" : "ERR");
    g_hasChart = true;
    InvalidateRect(hwnd, &CHART_RECT, TRUE);
}

static void handleRunFullSuite(HWND hwnd) {
    setLog("Running FULL benchmark suite (4 patterns x 4 sizes x 3 DS)...\r\nThis takes ~15-30 seconds (descending 100k SortedArray shifts O(N^2)). Please wait...\r\n");
    UpdateWindow(hwnd);
    SetCursor(LoadCursor(nullptr, IDC_WAIT));

    const vector<string> patterns = {"uniform", "ascending", "descending", "clustered"};
    const vector<size_t> sizes    = {10000, 25000, 50000, 100000};

    vector<BenchmarkResult> allResults;
    vector<BenchmarkResult> summary100k;

    string out = formatTableHeaderCRLF();
    bool allParityOk = true;
    BenchmarkResult lastUniform100k[3];
    bool hasUniform100k = false;

    for (size_t p = 0; p < patterns.size(); ++p) {
        for (size_t s = 0; s < sizes.size(); ++s) {
            vector<BenchmarkResult> batch = runSingleScenario("data", patterns[p], sizes[s]);
            if (batch.size() == 3) {
                if (batch[0].checksum != batch[1].checksum || batch[1].checksum != batch[2].checksum) {
                    allParityOk = false;
                }
                for (size_t i = 0; i < 3; ++i) {
                    out += formatResultRowCRLF(batch[i]);
                    allResults.push_back(batch[i]);
                    if (sizes[s] == 100000) summary100k.push_back(batch[i]);
                    if (patterns[p] == "uniform" && sizes[s] == 100000) {
                        lastUniform100k[i] = batch[i];
                        hasUniform100k = true;
                    }
                }
            }
        }
        out += string(95, '-') + "\r\n";
    }

    exportResultsCsv("benchmarks/benchmark_results.csv", allResults);
    exportResultsCsv("benchmarks/summary_100k.csv", summary100k);

    SetCursor(LoadCursor(nullptr, IDC_ARROW));

    out += "Exported: benchmarks/benchmark_results.csv & benchmarks/summary_100k.csv\r\n";
    out += "3-Way Parity Across All 16 Scenarios: " + string(allParityOk ? "PASSED" : "MISMATCH") + "\r\n";
    setLog(out);

    if (hasUniform100k) {
        for (int i = 0; i < 3; ++i) g_chartVals[i] = lastUniform100k[i].mixed20kMs;
        g_chartSubtitle = "uniform  |  N = 100000  |  Levels (P) = " +
                          to_string(lastUniform100k[0].uniqueLevelsAfterLoad) +
                          "  |  Full CSV Exported";
        g_hasChart = true;
        InvalidateRect(hwnd, &CHART_RECT, TRUE);
    }
}

static HWND makeCtrl(const char* cls, const char* text, DWORD style,
                     int x, int y, int w, int h, HWND parent, int id, HFONT font) {
    HWND hw = CreateWindowA(cls, text, WS_CHILD | WS_VISIBLE | style,
                            x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                            GetModuleHandle(nullptr), nullptr);
    if (font) SendMessageA(hw, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return hw;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_fontTitle = CreateFontA(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, "Segoe UI");
        g_fontBold  = CreateFontA(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, "Segoe UI");
        g_fontUI    = CreateFontA(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, "Segoe UI");
        g_fontMono  = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  FIXED_PITCH, "Consolas");
        g_bgBrush   = CreateSolidBrush(RGB(241, 245, 249));

        // ---- Left Column: Interactive Order Book ----
        makeCtrl("BUTTON", "Interactive Order Book (All 3 DS Synced)", BS_GROUPBOX,
                 16, 78, 430, 232, hwnd, 0, g_fontBold);

        makeCtrl("STATIC", "Price (ticks):", 0, 30, 108, 90, 20, hwnd, 0, g_fontUI);
        g_hPrice = makeCtrl("EDIT", "10050", WS_BORDER | ES_AUTOHSCROLL, 122, 104, 100, 24, hwnd, ID_EDIT_PRICE, g_fontUI);

        makeCtrl("STATIC", "Quantity:", 0, 238, 108, 66, 20, hwnd, 0, g_fontUI);
        g_hQty = makeCtrl("EDIT", "150", WS_BORDER | ES_AUTOHSCROLL, 306, 104, 122, 24, hwnd, ID_EDIT_QTY, g_fontUI);

        makeCtrl("BUTTON", "Add Order",    0, 30,  140, 128, 30, hwnd, ID_BTN_ADD, g_fontUI);
        makeCtrl("BUTTON", "Cancel Order", 0, 166, 140, 128, 30, hwnd, ID_BTN_CANCEL, g_fontUI);
        makeCtrl("BUTTON", "Lookup Price", 0, 302, 140, 126, 30, hwnd, ID_BTN_LOOKUP, g_fontUI);

        makeCtrl("STATIC", "Low Price:", 0, 30, 188, 90, 20, hwnd, 0, g_fontUI);
        g_hLow = makeCtrl("EDIT", "99500", WS_BORDER | ES_AUTOHSCROLL, 122, 184, 100, 24, hwnd, ID_EDIT_LOW, g_fontUI);

        makeCtrl("STATIC", "High Price:", 0, 238, 188, 66, 20, hwnd, 0, g_fontUI);
        g_hHigh = makeCtrl("EDIT", "100500", WS_BORDER | ES_AUTOHSCROLL, 306, 184, 122, 24, hwnd, ID_EDIT_HIGH, g_fontUI);

        makeCtrl("BUTTON", "Range Depth Query",  0, 30,  220, 194, 30, hwnd, ID_BTN_RANGE, g_fontUI);
        makeCtrl("BUTTON", "Best / Max Price",   0, 234, 220, 194, 30, hwnd, ID_BTN_BEST, g_fontUI);

        makeCtrl("BUTTON", "Load Sample (100 rows)", 0, 30,  260, 194, 32, hwnd, ID_BTN_SAMPLE, g_fontBold);
        makeCtrl("BUTTON", "Clear All Books",        0, 234, 260, 194, 32, hwnd, ID_BTN_CLEAR, g_fontUI);

        // ---- Left Column: Benchmark Controls ----
        makeCtrl("BUTTON", "Automated Benchmark Suite", BS_GROUPBOX,
                 16, 322, 430, 144, hwnd, 0, g_fontBold);

        makeCtrl("STATIC", "Price Pattern:", 0, 30, 354, 90, 20, hwnd, 0, g_fontUI);
        g_hPattern = makeCtrl("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                              122, 350, 130, 120, hwnd, ID_COMBO_PATTERN, g_fontUI);
        SendMessageA(g_hPattern, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("uniform"));
        SendMessageA(g_hPattern, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("ascending"));
        SendMessageA(g_hPattern, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("descending"));
        SendMessageA(g_hPattern, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("clustered"));
        SendMessageA(g_hPattern, CB_SETCURSEL, 0, 0);

        makeCtrl("STATIC", "Size (N):", 0, 264, 354, 58, 20, hwnd, 0, g_fontUI);
        g_hN = makeCtrl("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                        326, 350, 102, 120, hwnd, ID_COMBO_N, g_fontUI);
        SendMessageA(g_hN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("10000"));
        SendMessageA(g_hN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("25000"));
        SendMessageA(g_hN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("50000"));
        SendMessageA(g_hN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("100000"));
        SendMessageA(g_hN, CB_SETCURSEL, 3, 0); // Default 100k

        makeCtrl("BUTTON", "Run Selected Benchmark", 0, 30, 388, 398, 32, hwnd, ID_BTN_RUN_ONE, g_fontBold);
        makeCtrl("BUTTON", "Run Full Suite (4x4x3) && Export CSV", 0, 30, 426, 398, 30, hwnd, ID_BTN_RUN_ALL, g_fontUI);

        // ---- Left Column: Side-by-Side DS Status ----
        makeCtrl("BUTTON", "Live Side-by-Side Status & Memory", BS_GROUPBOX,
                 16, 478, 430, 172, hwnd, 0, g_fontBold);
        g_hStatus = makeCtrl("EDIT", "", WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOHSCROLL,
                             30, 504, 398, 130, hwnd, ID_EDIT_STATUS, g_fontMono);

        // ---- Right Column: Output Log & Benchmark Table ----
        makeCtrl("BUTTON", "Output Log & Benchmark Results", BS_GROUPBOX,
                 462, 78, 584, 322, hwnd, 0, g_fontBold);
        g_hLog = makeCtrl("EDIT",
                          "Welcome! Use the left panel to:\r\n"
                          "  1. Load data/sample_orders.csv (100 rows) and test Add / Cancel / Lookup / Range.\r\n"
                          "  2. Run a single-pattern benchmark to update the live chart below.\r\n"
                          "  3. Run the Full Suite to export benchmarks/benchmark_results.csv.\r\n\r\n"
                          "All 3 data structures run 100% from scratch in C++ (no STL containers).\r\n",
                          WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                          474, 102, 560, 286, hwnd, ID_EDIT_LOG, g_fontMono);

        refreshStatus();
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkColor(hdc, RGB(241, 245, 249));
        SetTextColor(hdc, RGB(15, 23, 42));
        return reinterpret_cast<LRESULT>(g_bgBrush);
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT client;
        GetClientRect(hwnd, &client);
        drawHeader(hdc, client.right);
        drawBarChart(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int64_t p = 0, q = 0, lo = 0, hi = 0;

        if (id == ID_BTN_ADD) {
            if (!parseInt64(g_hPrice, p) || !parseInt64(g_hQty, q) || q <= 0) {
                appendLog("[ERR] Enter valid integer Price and positive Qty.");
                return 0;
            }
            g_arr.addOrder(p, q);
            g_avl.addOrder(p, q);
            g_skip.addOrder(p, q);
            appendLog("[ADD] price=" + to_string(p) + ", qty=" + to_string(q) + " -> added to all 3 structures.");
            refreshStatus();
        } else if (id == ID_BTN_CANCEL) {
            if (!parseInt64(g_hPrice, p) || !parseInt64(g_hQty, q) || q <= 0) {
                appendLog("[ERR] Enter valid integer Price and positive Qty.");
                return 0;
            }
            bool r1 = g_arr.cancelOrder(p, q);
            bool r2 = g_avl.cancelOrder(p, q);
            bool r3 = g_skip.cancelOrder(p, q);
            appendLog("[CANCEL] price=" + to_string(p) + ", qty=" + to_string(q) +
                      " -> Array:" + (r1 ? "OK" : "MISS") +
                      " AVL:" + (r2 ? "OK" : "MISS") +
                      " Skip:" + (r3 ? "OK" : "MISS"));
            refreshStatus();
        } else if (id == ID_BTN_LOOKUP) {
            if (!parseInt64(g_hPrice, p)) {
                appendLog("[ERR] Enter a valid integer Price.");
                return 0;
            }
            int64_t v1 = 0, v2 = 0, v3 = 0;
            int32_t c1 = 0, c2 = 0, c3 = 0;
            bool f1 = g_arr.lookupPrice(p, v1, c1);
            bool f2 = g_avl.lookupPrice(p, v2, c2);
            bool f3 = g_skip.lookupPrice(p, v3, c3);
            if (f1 && f2 && f3) {
                appendLog("[LOOKUP] price=" + to_string(p) + " -> FOUND vol=" + to_string(v1) +
                          ", orders=" + to_string(c1) + " (all 3 matched)");
            } else {
                appendLog("[LOOKUP] price=" + to_string(p) + " -> NOT FOUND");
            }
        } else if (id == ID_BTN_RANGE) {
            if (!parseInt64(g_hLow, lo) || !parseInt64(g_hHigh, hi)) {
                appendLog("[ERR] Enter valid integer Low and High prices.");
                return 0;
            }
            int64_t s1 = g_arr.rangeDepthQuery(lo, hi);
            int64_t s2 = g_avl.rangeDepthQuery(lo, hi);
            int64_t s3 = g_skip.rangeDepthQuery(lo, hi);
            appendLog("[RANGE] [" + to_string(lo) + ", " + to_string(hi) + "] -> Array=" + to_string(s1) +
                      ", AVL=" + to_string(s2) + ", Skip=" + to_string(s3));
        } else if (id == ID_BTN_BEST) {
            int64_t bp = 0, bv = 0, mp = 0, mv = 0;
            if (g_arr.getBestPrice(bp, bv) && g_arr.getMaxPrice(mp, mv)) {
                appendLog("[BEST/MAX] Best Ask (Lowest)=" + to_string(bp) + " (vol=" + to_string(bv) +
                          ")  |  Highest=" + to_string(mp) + " (vol=" + to_string(mv) + ")");
            } else {
                appendLog("[BEST/MAX] Order book is empty.");
            }
        } else if (id == ID_BTN_SAMPLE) {
            vector<OrderRecord> sample = loadOrdersCsv("data/sample_orders.csv");
            if (sample.empty()) {
                appendLog("[ERR] Could not open data/sample_orders.csv (run from project root folder).");
                return 0;
            }
            g_arr.clear(); g_avl.clear(); g_skip.clear();
            for (size_t i = 0; i < sample.size(); ++i) {
                g_arr.addOrder(sample[i].price, sample[i].qty);
                g_avl.addOrder(sample[i].price, sample[i].qty);
                g_skip.addOrder(sample[i].price, sample[i].qty);
            }
            appendLog("[LOAD] Loaded " + to_string(sample.size()) + " sample orders from data/sample_orders.csv.");
            refreshStatus();
        } else if (id == ID_BTN_CLEAR) {
            g_arr.clear(); g_avl.clear(); g_skip.clear();
            appendLog("[CLEAR] All 3 order books cleared.");
            refreshStatus();
        } else if (id == ID_BTN_RUN_ONE) {
            handleRunSelected(hwnd);
        } else if (id == ID_BTN_RUN_ALL) {
            handleRunFullSuite(hwnd);
        }
        return 0;
    }

    case WM_DESTROY:
        if (g_fontUI) DeleteObject(g_fontUI);
        if (g_fontBold) DeleteObject(g_fontBold);
        if (g_fontTitle) DeleteObject(g_fontTitle);
        if (g_fontMono) DeleteObject(g_fontMono);
        if (g_bgBrush) DeleteObject(g_bgBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    INITCOMMONCONTROLSEX icc = {sizeof(INITCOMMONCONTROLSEX), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    const char* CLASS_NAME = "LOBBenchmarkGUIClass";
    WNDCLASSA wc = {};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(241, 245, 249));
    RegisterClassA(&wc);

    int winW = 1078;
    int winH = 706;
    int posX = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
    int posY = (GetSystemMetrics(SM_CYSCREEN) - winH) / 2;

    HWND hwnd = CreateWindowA(
        CLASS_NAME,
        "Limit Order Book Price Level Index - GUI (250201083)",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        posX, posY, winW, winH,
        nullptr, nullptr, hInst, nullptr);

    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return static_cast<int>(msg.wParam);
}
