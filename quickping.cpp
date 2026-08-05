#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <commctrl.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#define IDC_IP1        2001
#define IDC_IP2        2002
#define IDC_IP3        2003
#define IDC_RSTART     2004
#define IDC_REND       2005
#define IDC_TIMEOUT    2006
#define IDC_THREADS    2007
#define IDC_BTN_START  2008
#define IDC_BTN_STOP   2009
#define IDC_BTN_MODE   2010
#define IDC_STATUS     2011
#define IDC_DISPLAY    2012
#define IDC_LISTVIEW   2013
#define IDC_LABEL_BASE 2100
#define IDC_LBL_IP     (IDC_LABEL_BASE+0)
#define IDC_LBL_DOT1   (IDC_LABEL_BASE+1)
#define IDC_LBL_DOT2   (IDC_LABEL_BASE+2)
#define IDC_LBL_RANGE  (IDC_LABEL_BASE+3)
#define IDC_LBL_TILDE  (IDC_LABEL_BASE+4)
#define IDC_LBL_TIMEO  (IDC_LABEL_BASE+5)
#define IDC_LBL_MS     (IDC_LABEL_BASE+6)
#define IDC_LBL_THRD   (IDC_LABEL_BASE+7)

#define WM_UPDATE_UI   (WM_USER + 200)
#define WM_SCAN_DONE   (WM_USER + 201)

enum { ST_UNKNOWN = 0, ST_OK = 1, ST_FAIL = 2 };

struct AppState {
    HWND hMain, hDisplay, hList, hStatus;
    HWND hStart, hStop, hMode;
    HWND hIP1, hIP2, hIP3, hRStart, hREnd, hTimeout, hThreads;

    int ip1, ip2, ip3, rStart, rEnd, timeout, threads, total;

    std::atomic<bool> scanning{false};
    std::atomic<bool> stopReq{false};
    std::atomic<int>  nextIdx{0};
    std::atomic<int>  doneCnt{0};
    std::atomic<int>  foundCnt{0};

    int    results[256];
    DWORD  times[256];
    wchar_t hostnames[256][64];

    std::vector<std::thread> workers;
    bool graphMode; // true=graphical, false=table
    bool firstPaint;

    AppState() {
        for (int i = 0; i < 256; i++) {
            results[i] = ST_UNKNOWN; times[i] = 0; hostnames[i][0] = 0;
        }
        graphMode = true;
        firstPaint = true;
    }
};

static AppState* g_app = nullptr;

static void BuildIPStr(int a, int b, int c, int d, char* buf, size_t sz) {
    snprintf(buf, sz, "%d.%d.%d.%d", a, b, c, d);
}

static bool PingIP(const char* ip, DWORD timeoutMs, DWORD* outMs) {
    ULONG addr = inet_addr(ip);
    if (addr == INADDR_NONE) return false;

    const int retries = 3;
    for (int attempt = 0; attempt < retries; attempt++) {
        HANDLE h = IcmpCreateFile();
        if (h == INVALID_HANDLE_VALUE) return false;

        BYTE reply[sizeof(ICMP_ECHO_REPLY) + 32];
        DWORD ret = IcmpSendEcho(h, addr, nullptr, 0, nullptr, reply, sizeof(reply), timeoutMs);
        IcmpCloseHandle(h);

        if (ret == 0) continue;

        auto* r = (PICMP_ECHO_REPLY)reply;
        if (r->Status == IP_SUCCESS) {
            *outMs = r->RoundTripTime;
            return true;
        }
    }
    return false;
}

static void WorkerThread(AppState* app) {
    char ip[16];
    DWORD t = 0;
    for (;;) {
        if (app->stopReq.load()) break;
        int idx = app->nextIdx.fetch_add(1);
        if (idx >= app->total) break;
        int lo = app->rStart + idx;
        BuildIPStr(app->ip1, app->ip2, app->ip3, lo, ip, sizeof(ip));
        bool ok = PingIP(ip, (DWORD)app->timeout, &t);
        app->results[lo] = ok ? ST_OK : ST_FAIL;
        app->times[lo] = t;
        app->doneCnt.fetch_add(1);
        if (ok) {
            app->foundCnt.fetch_add(1);
            struct sockaddr_in sa = {};
            sa.sin_family = AF_INET;
            sa.sin_addr.s_addr = inet_addr(ip);
            wchar_t host[64] = L"";
            GetNameInfoW((SOCKADDR*)&sa, sizeof(sa), host, 64, NULL, 0, 0);
            wcsncpy(app->hostnames[lo], host, 63);
            app->hostnames[lo][63] = 0;
        } else {
            app->hostnames[lo][0] = 0;
        }
        PostMessage(app->hMain, WM_UPDATE_UI, (WPARAM)lo, 0);
    }
}

static void ReadSettings(AppState* app) {
    wchar_t buf[16];
    GetWindowTextW(app->hIP1, buf, 16);      app->ip1 = _wtoi(buf);
    GetWindowTextW(app->hIP2, buf, 16);      app->ip2 = _wtoi(buf);
    GetWindowTextW(app->hIP3, buf, 16);      app->ip3 = _wtoi(buf);
    GetWindowTextW(app->hRStart, buf, 16);   app->rStart = _wtoi(buf);
    GetWindowTextW(app->hREnd, buf, 16);     app->rEnd = _wtoi(buf);
    GetWindowTextW(app->hTimeout, buf, 16);  app->timeout = _wtoi(buf);
    GetWindowTextW(app->hThreads, buf, 16);  app->threads = _wtoi(buf);

    if (app->ip1 < 0 || app->ip1 > 255) app->ip1 = 192;
    if (app->ip2 < 0 || app->ip2 > 255) app->ip2 = 168;
    if (app->ip3 < 0 || app->ip3 > 255) app->ip3 = 1;
    if (app->rStart < 0 || app->rStart > 255) app->rStart = 1;
    if (app->rEnd < 0 || app->rEnd > 255) app->rEnd = 254;
    if (app->rStart > app->rEnd) { int t = app->rStart; app->rStart = app->rEnd; app->rEnd = t; }
    if (app->timeout < 100) app->timeout = 100;
    if (app->timeout > 60000) app->timeout = 60000;
    if (app->threads < 1) app->threads = 1;
    if (app->threads > 256) app->threads = 256;
    app->total = app->rEnd - app->rStart + 1;
    if (app->total < 1) app->total = 1;
}

static void UpdateStatus(AppState* app) {
    wchar_t txt[128];
    if (app->scanning.load()) {
        swprintf(txt, 128, L"扫描中... %d / %d 已完成，发现 %d 个主机",
            app->doneCnt.load(), app->total, app->foundCnt.load());
    } else if (app->doneCnt.load() > 0) {
        swprintf(txt, 128, L"完成。已扫描 %d 个 IP，发现 %d 个主机。",
            app->total, app->foundCnt.load());
    } else {
        swprintf(txt, 128, L"就绪。点击 [开始] 扫描。");
    }
    SetWindowTextW(app->hStatus, txt);
}

static void StartScan(AppState* app) {
    if (app->scanning.load()) return;
    ReadSettings(app);

    for (int i = 0; i < 256; i++) { app->results[i] = ST_UNKNOWN; app->times[i] = 0; app->hostnames[i][0] = 0; }

    app->scanning.store(true);
    app->stopReq.store(false);
    app->nextIdx.store(0);
    app->doneCnt.store(0);
    app->foundCnt.store(0);

    EnableWindow(app->hStart, FALSE);
    EnableWindow(app->hStop, TRUE);
    EnableWindow(app->hIP1, FALSE);
    EnableWindow(app->hIP2, FALSE);
    EnableWindow(app->hIP3, FALSE);
    EnableWindow(app->hRStart, FALSE);
    EnableWindow(app->hREnd, FALSE);
    EnableWindow(app->hTimeout, FALSE);
    EnableWindow(app->hThreads, FALSE);

    app->workers.clear();
    int n = app->threads;
    if (n > app->total) n = app->total;
    for (int i = 0; i < n; i++) {
        app->workers.emplace_back(WorkerThread, app);
    }

    InvalidateRect(app->hDisplay, nullptr, TRUE);
    if (!app->graphMode) InvalidateRect(app->hList, nullptr, TRUE);
    UpdateStatus(app);
}

static void StopScan(AppState* app) {
    app->stopReq.store(true);
    for (auto& t : app->workers) {
        if (t.joinable()) t.join();
    }
    app->workers.clear();
    app->scanning.store(false);

    EnableWindow(app->hStart, TRUE);
    EnableWindow(app->hStop, FALSE);
    EnableWindow(app->hIP1, TRUE);
    EnableWindow(app->hIP2, TRUE);
    EnableWindow(app->hIP3, TRUE);
    EnableWindow(app->hRStart, TRUE);
    EnableWindow(app->hREnd, TRUE);
    EnableWindow(app->hTimeout, TRUE);
    EnableWindow(app->hThreads, TRUE);

    InvalidateRect(app->hDisplay, nullptr, TRUE);
    if (!app->graphMode) InvalidateRect(app->hList, nullptr, TRUE);
    UpdateStatus(app);
}

static void DrawGrid(HDC hdc, const RECT& rc, AppState* app) {
    RECT crc = rc;
    InflateRect(&crc, -4, -4);
    int aw = crc.right - crc.left;
    int ah = crc.bottom - crc.top;
    if (aw < 10 || ah < 10) return;

    int count = app->total;
    if (count < 1) return;

    int gap = 2;
    int cols = 1;
    int bestArea = 0;
    for (int tryC = 1; tryC <= count; tryC++) {
        int cw = (aw + gap) / tryC - gap;
        if (cw < 1) break;
        int rws = (count + tryC - 1) / tryC;
        int ch = (ah + gap) / rws - gap;
        if (ch < 1) continue;
        int area = cw * ch;
        if (area > bestArea) { bestArea = area; cols = tryC; }
    }
    int rows = (count + cols - 1) / cols;
    int cellW = (aw + gap) / cols - gap;
    int cellH = (ah + gap) / rows - gap;
    if (cellW < 4) cellW = 4;
    if (cellH < 4) cellH = 4;

    int startX = crc.left + (aw - (cellW + gap) * cols + gap) / 2;
    int startY = crc.top  + (ah - (cellH + gap) * rows + gap) / 2;

    HFONT hFont = CreateFontW(cellH > 16 ? cellH - 6 : 10, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Consolas");
    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(40, 40, 40));

    for (int i = 0; i < count; i++) {
        int col = i % cols;
        int row = i / cols;
        int x = startX + col * (cellW + gap);
        int y = startY + row * (cellH + gap);

        int lo = app->rStart + i;
        int state = app->results[lo];

        COLORREF fill;
        switch (state) {
            case ST_OK:    fill = RGB(60, 200, 60);  break;
            case ST_FAIL:  fill = RGB(220, 60, 60);  break;
            default:       fill = RGB(190, 190, 190); break;
        }

        HBRUSH hbr = CreateSolidBrush(fill);
        HPEN hpn = CreatePen(PS_SOLID, 1, RGB(140, 140, 140));
        HBRUSH hbrOld = (HBRUSH)SelectObject(hdc, hbr);
        HPEN hpnOld = (HPEN)SelectObject(hdc, hpn);

        RoundRect(hdc, x, y, x + cellW, y + cellH, 3, 3);

        SelectObject(hdc, hbrOld);
        SelectObject(hdc, hpnOld);
        DeleteObject(hbr);
        DeleteObject(hpn);

        if (cellW >= 20 && cellH >= 14) {
            wchar_t num[8];
            swprintf(num, 8, L"%d", lo);
            RECT tr = {x, y, x + cellW, y + cellH};
            DrawTextW(hdc, num, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    SelectObject(hdc, hOldFont);
    DeleteObject(hFont);
}

static void InitListView(HWND hwndList) {
    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMNW col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

    col.cx = 150; col.pszText = (LPWSTR)L"IP 地址"; col.iSubItem = 0;
    ListView_InsertColumn(hwndList, 0, &col);
    col.cx = 80; col.pszText = (LPWSTR)L"状态"; col.iSubItem = 1;
    ListView_InsertColumn(hwndList, 1, &col);
    col.cx = 140; col.pszText = (LPWSTR)L"响应 (毫秒)"; col.iSubItem = 2;
    ListView_InsertColumn(hwndList, 2, &col);
    col.cx = 160; col.pszText = (LPWSTR)L"主机名"; col.iSubItem = 3;
    ListView_InsertColumn(hwndList, 3, &col);
}

static void RefreshListView(AppState* app) {
    ListView_DeleteAllItems(app->hList);
    for (int lo = app->rStart; lo <= app->rEnd; lo++) {
        if (app->results[lo] == ST_UNKNOWN) continue;
        wchar_t ip[20], st[20], tm[20];
        swprintf(ip, 20, L"%d.%d.%d.%d", app->ip1, app->ip2, app->ip3, lo);
        swprintf(st, 20, app->results[lo] == ST_OK ? L"在线" : L"超时");
        if (app->results[lo] == ST_OK)
            swprintf(tm, 20, L"%lu ms", app->times[lo]);
        else
            swprintf(tm, 20, L"-");

        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = lo - app->rStart;
        item.pszText = ip;
        ListView_InsertItem(app->hList, &item);
        ListView_SetItemText(app->hList, lo - app->rStart, 1, st);
        ListView_SetItemText(app->hList, lo - app->rStart, 2, tm);
        ListView_SetItemText(app->hList, lo - app->rStart, 3,
            (LPWSTR)(app->hostnames[lo][0] ? app->hostnames[lo] : L"-"));
    }
}

static LRESULT CALLBACK DisplayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBM = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
            HBITMAP oldBM = (HBITMAP)SelectObject(memDC, memBM);

            HBRUSH bg = CreateSolidBrush(RGB(245, 245, 245));
            FillRect(memDC, &rc, bg);
            DeleteObject(bg);

            DrawGrid(memDC, rc, app);

            BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldBM);
            DeleteObject(memBM);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void DetectLocalIP(AppState* app) {
    ULONG bufLen = sizeof(IP_ADAPTER_INFO) * 16;
    std::vector<BYTE> buffer(bufLen);
    PIP_ADAPTER_INFO pAI = (PIP_ADAPTER_INFO)buffer.data();

    DWORD ret = GetAdaptersInfo(pAI, &bufLen);
    if (ret == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(bufLen);
        pAI = (PIP_ADAPTER_INFO)buffer.data();
        ret = GetAdaptersInfo(pAI, &bufLen);
    }
    if (ret != NO_ERROR) return;

    for (PIP_ADAPTER_INFO p = pAI; p != NULL; p = p->Next) {
        if (strcmp(p->IpAddressList.IpAddress.String, "0.0.0.0") == 0) continue;
        if (strncmp(p->IpAddressList.IpAddress.String, "127.", 4) == 0) continue;

        int a, b, c, d;
        if (sscanf(p->IpAddressList.IpAddress.String, "%d.%d.%d.%d", &a, &b, &c, &d) == 4) {
            wchar_t buf[16];
            swprintf(buf, 16, L"%d", a); SetWindowTextW(app->hIP1, buf);
            swprintf(buf, 16, L"%d", b); SetWindowTextW(app->hIP2, buf);
            swprintf(buf, 16, L"%d", c); SetWindowTextW(app->hIP3, buf);
            break;
        }
    }
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_CREATE: {
            app = new AppState();
            g_app = app;
            app->hMain = hwnd;

            HINSTANCE hi = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);

            auto cStatic = [hi](LPCWSTR txt, int id, HWND parent) -> HWND {
                return CreateWindowW(L"STATIC", txt, WS_CHILD | WS_VISIBLE | SS_CENTER,
                    0, 0, 50, 20, parent, (HMENU)(INT_PTR)id, hi, nullptr);
            };
            auto cEdit = [hi](LPCWSTR txt, int id, HWND parent) -> HWND {
                return CreateWindowW(L"EDIT", txt,
                    WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_NUMBER | ES_CENTER,
                    0, 0, 40, 22, parent, (HMENU)(INT_PTR)id, hi, nullptr);
            };
            auto cBtn = [hi](LPCWSTR txt, int id, HWND parent) -> HWND {
                return CreateWindowW(L"BUTTON", txt,
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                    0, 0, 80, 26, parent, (HMENU)(INT_PTR)id, hi, nullptr);
            };

            cStatic(L"IP：", IDC_LBL_IP, hwnd);
            app->hIP1 = cEdit(L"192", IDC_IP1, hwnd);
            cStatic(L".", IDC_LBL_DOT1, hwnd);
            app->hIP2 = cEdit(L"168", IDC_IP2, hwnd);
            cStatic(L".", IDC_LBL_DOT2, hwnd);
            app->hIP3 = cEdit(L"1", IDC_IP3, hwnd);
            cStatic(L"范围：", IDC_LBL_RANGE, hwnd);
            app->hRStart = cEdit(L"1", IDC_RSTART, hwnd);
            cStatic(L"~", IDC_LBL_TILDE, hwnd);
            app->hREnd = cEdit(L"254", IDC_REND, hwnd);

            cStatic(L"超时：", IDC_LBL_TIMEO, hwnd);
            app->hTimeout = cEdit(L"200", IDC_TIMEOUT, hwnd);
            cStatic(L"毫秒", IDC_LBL_MS, hwnd);
            cStatic(L"线程数：", IDC_LBL_THRD, hwnd);
            app->hThreads = cEdit(L"20", IDC_THREADS, hwnd);

            app->hStatus = CreateWindowW(L"STATIC", L"就绪。点击 [开始] 扫描。",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 400, 20, hwnd, (HMENU)(INT_PTR)IDC_STATUS, hi, nullptr);

            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = DisplayProc;
            wc.hInstance = hi;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
            wc.lpszClassName = L"QuickPingDisplay";
            RegisterClassExW(&wc);

            app->hDisplay = CreateWindowExW(0, L"QuickPingDisplay", L"",
                WS_CHILD | WS_VISIBLE | WS_BORDER,
                0, 0, 600, 300, hwnd, (HMENU)(INT_PTR)IDC_DISPLAY, hi, nullptr);

            app->hList = CreateWindowExW(0, WC_LISTVIEWW, L"",
                WS_CHILD | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
                0, 0, 600, 300, hwnd, (HMENU)(INT_PTR)IDC_LISTVIEW, hi, nullptr);
            InitListView(app->hList);

            ShowWindow(app->hList, SW_HIDE);

            app->hStart = cBtn(L"开始", IDC_BTN_START, hwnd);
            app->hStop  = cBtn(L"停止", IDC_BTN_STOP, hwnd);
            app->hMode  = cBtn(L"表格模式", IDC_BTN_MODE, hwnd);
            EnableWindow(app->hStop, FALSE);

            DetectLocalIP(app);
            ReadSettings(app);
            return 0;
        }

        case WM_SIZE: {
            int w = LOWORD(lp), h = HIWORD(lp);
            int m = 8, g = 4, rh = 22, x, y;

            auto place = [](HWND c, int px, int py, int pw, int ph) {
                SetWindowPos(c, nullptr, px, py, pw, ph, SWP_NOZORDER);
            };
            auto pStatic = [&](int id, int px, int py, int pw) {
                place(GetDlgItem(hwnd, id), px, py, pw, rh);
            };

            y = m;
            x = m;
            pStatic(IDC_LBL_IP, x, y, 30); x += 32;
            place(app->hIP1, x, y+1, 42, rh-1); x += 45;
            pStatic(IDC_LBL_DOT1, x, y, 10); x += 12;
            place(app->hIP2, x, y+1, 42, rh-1); x += 45;
            pStatic(IDC_LBL_DOT2, x, y, 10); x += 12;
            place(app->hIP3, x, y+1, 42, rh-1); x += 50;
            pStatic(IDC_LBL_RANGE, x, y, 48); x += 50;
            place(app->hRStart, x, y+1, 42, rh-1); x += 45;
            pStatic(IDC_LBL_TILDE, x, y, 12); x += 14;
            place(app->hREnd, x, y+1, 42, rh-1);

            y += rh + g;
            x = m;
            pStatic(IDC_LBL_TIMEO, x, y, 48); x += 50;
            place(app->hTimeout, x, y+1, 52, rh-1); x += 56;
            pStatic(IDC_LBL_MS, x, y, 32); x += 36;
            pStatic(IDC_LBL_THRD, x, y, 66); x += 68;
            place(app->hThreads, x, y+1, 52, rh-1);

            y += rh + g;
            place(app->hStatus, m, y, w - 2*m, rh);
            y += rh + g + 4;

            int btnH = rh + 6;
            int btnY = h - btnH - m;
            int btnW = 90;
            place(app->hStart, m, btnY, btnW, btnH);
            place(app->hStop, m + btnW + g, btnY, btnW, btnH);
            place(app->hMode, m + 2*(btnW+g) + 20, btnY, 120, btnH);

            int dispY = y;
            int dispH = btnY - dispY - g;
            if (dispH < 20) dispH = 20;
            place(app->hDisplay, m, dispY, w - 2*m, dispH);
            place(app->hList, m, dispY, w - 2*m, dispH);
            InvalidateRect(app->hDisplay, nullptr, TRUE);
            return 0;
        }

        case WM_UPDATE_UI: {
            if (app->graphMode) {
                InvalidateRect(app->hDisplay, nullptr, FALSE);
            } else {
                RefreshListView(app);
            }
            UpdateStatus(app);
            if (!app->scanning.load() && app->workers.empty()) {
            } else if (app->doneCnt.load() >= app->total) {
                PostMessage(hwnd, WM_SCAN_DONE, 0, 0);
            }
            return 0;
        }

        case WM_SCAN_DONE: {
            StopScan(app);
            return 0;
        }

        case WM_COMMAND: {
            WORD id = LOWORD(wp);
            switch (id) {
                case IDC_BTN_START:
                    StartScan(app);
                    break;
                case IDC_BTN_STOP:
                    StopScan(app);
                    break;
                case IDC_BTN_MODE:
                    app->graphMode = !app->graphMode;
                    if (app->graphMode) {
                        ShowWindow(app->hList, SW_HIDE);
                        ShowWindow(app->hDisplay, SW_SHOW);
                        SetWindowTextW(app->hMode, L"表格模式");
                        InvalidateRect(app->hDisplay, nullptr, TRUE);
                    } else {
                        ShowWindow(app->hDisplay, SW_HIDE);
                        ShowWindow(app->hList, SW_SHOW);
                        SetWindowTextW(app->hMode, L"图形模式");
                        RefreshListView(app);
                    }
                    break;
            }
            return 0;
        }

        case WM_CLOSE:
            if (app->scanning.load()) {
                app->stopReq.store(true);
                for (auto& t : app->workers) {
                    if (t.joinable()) t.join();
                }
                app->workers.clear();
                app->scanning.store(false);
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            delete app;
            g_app = nullptr;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    INITCOMMONCONTROLSEX icex = { sizeof(icex), ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icex);

    WNDCLASSEXW wc = {};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = MainWndProc;
    wc.hInstance     = hInst;
    wc.hIcon         = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"QuickPingMain";
    RegisterClassExW(&wc);

    int w = 840, h = 560;
    HWND hwnd = CreateWindowExW(WS_EX_CONTROLPARENT, L"QuickPingMain", L"QuickPing - 局域网扫描器",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, w, h,
        nullptr, nullptr, hInst, nullptr);

    SetWindowPos(hwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    WSACleanup();
    return (int)msg.wParam;
}
