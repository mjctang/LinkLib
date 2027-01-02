#include "app.h"
#include "store.h"
#include "validation.h"

#include <commctrl.h>
#include <commdlg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>

namespace {

const int SIDE = 178, TOP = 56;
const int NAV = 100;

enum {
    ID_NEW = 200, ID_EDIT, ID_DEL, ID_LEND, ID_BACK, ID_EXPORT,
    ID_RELOAD, ID_SAVE, ID_CHECK, ID_CLEARLOG, ID_THEME, ID_CMDS,
    ID_SEG_UP, ID_SEG_DOWN, ID_LOAN_NEW, ID_LOAN_BACK,
    ID_HELP_NEW, ID_HELP_CMDS, ID_SET_THEME,
    ID_DAYS_DOWN, ID_DAYS_UP,
    ID_EXPORT_LOANS, 
    ID_ROW = 600
};

const char* PAGES[7] = {"概览", "书目", "借阅", "统计", "日志", "设置", "帮助"};
const char* SUBS[7] = {
    "图书馆一览 / Dashboard", "图书管理 / Books", "借还记录 / Loans",
    "统计报表 / Statistics", "操作日志 / Logs", "设置 / Settings", "使用说明 / Help"
};
const char* CATS[6] = {"文学", "理工", "经管", "艺术", "历史", "其他"};
const char* STATES[4] = {"在馆", "借出", "预约", "注销"};

struct R { int x, y, w, h; };
struct Hot { R r; int id; };

struct App {
    HWND hwnd, hList, hSearch, hSort;
    Store db;
    int W, H, page, sel, selLoan, hover;
    bool dark;
    char filter[128];
    HFONT f12, f14, f16, f22, fb14, mono;
    COLORREF bg, card, line, txt, dim, accent, side, sideSel, soft, warn;
    Hot hot[160];
    int hotN;
} a;

R gSearch, gSort, gTable, gDetail, gLoanList, gLoanSide;

// ---------- 小工具 ----------

std::wstring toW(const char* s) {
    if (!s) return std::wstring();
    int n = (int)strlen(s);
    if (!n) return std::wstring();
    int k = MultiByteToWideChar(CP_UTF8, 0, s, n, NULL, 0);
    std::wstring w((size_t)k, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, n, &w[0], k);
    return w;
}

std::string toU(const wchar_t* w, int len = -1) {
    if (!w) return std::string();
    if (len < 0) len = lstrlenW(w);
    if (!len) return std::string();
    int k = WideCharToMultiByte(CP_UTF8, 0, w, len, NULL, 0, NULL, NULL);
    std::string s((size_t)k, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, len, &s[0], k, NULL, NULL);
    return s;
}

std::string num(long long v) {
    std::ostringstream o;
    o << v;
    return o.str();
}

std::string low(std::string s) {
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = (char)(s[i] + 32);
    return s;
}

std::string editText(HWND h) {
    int n = (int)GetWindowTextLengthW(h);
    if (n <= 0) return std::string();
    std::wstring w((size_t)n + 1, L'\0');
    GetWindowTextW(h, &w[0], n + 1);
    return toU(w.c_str(), n);
}

void colors() {
    if (a.dark) {
        a.bg = RGB(23, 26, 32);   a.card = RGB(32, 36, 44);
        a.line = RGB(52, 59, 71); a.txt = RGB(230, 234, 242);
        a.dim = RGB(140, 150, 166); a.accent = RGB(76, 130, 255);
        a.side = RGB(27, 31, 38); a.sideSel = RGB(43, 54, 80);
        a.soft = RGB(40, 46, 56); a.warn = RGB(255, 122, 122);
    } else {
        a.bg = RGB(244, 246, 250); a.card = RGB(255, 255, 255);
        a.line = RGB(225, 231, 240); a.txt = RGB(27, 36, 48);
        a.dim = RGB(122, 134, 153); a.accent = RGB(47, 111, 237);
        a.side = RGB(255, 255, 255); a.sideSel = RGB(232, 239, 253);
        a.soft = RGB(240, 243, 249); a.warn = RGB(196, 52, 52);
    }
}

HFONT font(int h, bool bold = false, const wchar_t* face = L"Microsoft YaHei") {
    return CreateFontW(-h, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

void box(HDC h, R r, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pn = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ o1 = SelectObject(h, br), o2 = SelectObject(h, pn);
    RoundRect(h, r.x, r.y, r.x + r.w, r.y + r.h, 7, 7);
    SelectObject(h, o1); SelectObject(h, o2);
    DeleteObject(br); DeleteObject(pn);
}

void rect(HDC h, R r, COLORREF c) {
    HBRUSH br = CreateSolidBrush(c);
    RECT rr = { r.x, r.y, r.x + r.w, r.y + r.h };
    FillRect(h, &rr, br);
    DeleteObject(br);
}

void text(HDC h, int x, int y, int w, int hh, const char* s,
          COLORREF c, HFONT f, UINT fmt = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
    SetBkMode(h, TRANSPARENT);
    SetTextColor(h, c);
    HGDIOBJ old = SelectObject(h, f);
    std::wstring ws = toW(s);
    RECT rr = { x, y, x + w, y + hh };
    DrawTextW(h, ws.c_str(), -1, &rr, fmt);
    SelectObject(h, old);
}

void addHot(R r, int id) {
    if (a.hotN < 160) { a.hot[a.hotN].r = r; a.hot[a.hotN].id = id; ++a.hotN; }
}

R hotRect(int id) {
    for (int i = 0; i < a.hotN; ++i) if (a.hot[i].id == id) return a.hot[i].r;
    R z = { 0, 0, 0, 0 };
    return z;
}

int hit(int x, int y) {
    for (int i = a.hotN - 1; i >= 0; --i) {
        R r = a.hot[i].r;
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return a.hot[i].id;
    }
    return 0;
}

void btn(HDC h, int id, const char* s, bool primary = false) {
    R r = hotRect(id);
    if (r.w <= 0) return;
    COLORREF f = primary ? a.accent : (a.hover == id ? a.soft : a.card);
    box(h, r, f, primary ? f : a.line);
    text(h, r.x, r.y, r.w, r.h, s, primary ? RGB(255, 255, 255) : a.txt,
         a.fb14, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void card(HDC h, R r, const char* title, const char* sub = 0) {
    box(h, r, a.card, a.line);
    text(h, r.x + 14, r.y + 10, r.w - 28, 20, title, a.txt, a.fb14);
    if (sub) text(h, r.x + 14, r.y + 30, r.w - 28, 16, sub, a.dim, a.f12);
    rect(h, { r.x + 14, r.y + (sub ? 50 : 36), r.w - 28, 1 }, a.line);
}

R content() {
    R c = { SIDE + 18, TOP + 18, a.W - SIDE - 36, a.H - TOP - 36 };
    if (c.w < 200) c.w = 200;
    if (c.h < 100) c.h = 100;
    return c;
}

// ---------- 数据辅助 ----------

int sysToday() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

void logLine(const std::string& s) {
    a.db.addLog(s.c_str());
    FILE* f = fopen("data/ops.log", "a");
    if (f) { fprintf(f, "%s\n", s.c_str()); fclose(f); }
}

void loadOps() {
    FILE* f = fopen("data/ops.log", "r");
    if (!f) return;
    char s[256];
    while (fgets(s, sizeof(s), f)) {
        int n = (int)strlen(s);
        while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
        if (n) a.db.addLog(s);
    }
    fclose(f);
}

void stats(int* cat, int* st, long long& sum, int& mx, int& mn) {
    memset(cat, 0, sizeof(int) * 6);
    memset(st, 0, sizeof(int) * 4);
    sum = 0; mx = -1; mn = 999999;
    int p = a.db.head, k = 0;
    while (p != NIL) {
        Book& b = a.db.pool[p].b;
        int ci = b.cat >= 'A' && b.cat <= 'F' ? b.cat - 'A' : 5;
        ++cat[ci];
        if (b.state >= 0 && b.state < 4) ++st[b.state];
        sum += b.cnt;
        if (b.cnt > mx) mx = b.cnt;
        if (b.cnt < mn) mn = b.cnt;
        ++k;
        p = a.db.pool[p].next;
    }
    if (!k) mn = 0;
}

std::string statusOf(int s) { return s >= 0 && s < 4 ? STATES[s] : "?"; }
std::string catOf(char c) {
    int i = c >= 'A' && c <= 'F' ? c - 'A' : 5;
    return CATS[i];
}

std::string cell(int col, int p) {
    Book& b = a.db.pool[p].b;
    switch (col) {
        case 0: return num(b.id);
        case 1: return std::string(b.title);
        case 2: return catOf(b.cat);
        case 3: return statusOf(b.state);
        case 4: return num(b.cnt);
        case 5: return num(b.date);
        case 6: return num(p);
        case 7: return num(a.db.pool[p].next);
        default: return "";
    }
}

bool match(int p) {
    std::string q = low(a.filter);
    if (q.empty()) return true;
    return low(std::string(a.db.pool[p].b.title)).find(q) != std::string::npos ||
           low(num(a.db.pool[p].b.id)).find(q) != std::string::npos;
}

void refreshList() {
    if (!a.hList) return;
    std::string s = editText(a.hSearch);
    strncpy(a.filter, s.c_str(), 127);
    a.filter[127] = 0;
    SendMessageW(a.hList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(a.hList, LVM_DELETEALLITEMS, 0, 0);
    int p = a.db.head, row = 0;
    while (p != NIL) {
        if (match(p)) {
            LVITEMW it;
            ZeroMemory(&it, sizeof(it));
            it.mask = LVIF_TEXT | LVIF_PARAM;
            it.iItem = row;
            it.lParam = (LPARAM)p;
            std::wstring w = toW(cell(0, p).c_str());
            it.pszText = const_cast<LPWSTR>(w.c_str());
            int k = (int)SendMessageW(a.hList, LVM_INSERTITEMW, 0, (LPARAM)&it);
            if (k >= 0) {
                for (int c = 1; c < 8; ++c) {
                    std::wstring t = toW(cell(c, p).c_str());
                    LVITEMW sub;
                    ZeroMemory(&sub, sizeof(sub));
                    sub.iSubItem = c;
                    sub.pszText = const_cast<LPWSTR>(t.c_str());
                    SendMessageW(a.hList, LVM_SETITEMTEXTW, (WPARAM)k, (LPARAM)&sub);
                }
            }
            ++row;
        }
        p = a.db.pool[p].next;
    }
    SendMessageW(a.hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(a.hList, NULL, TRUE);
}

void applyListColors() {
    if (!a.hList) return;
    SendMessageW(a.hList, LVM_SETBKCOLOR, 0, (LPARAM)a.card);
    SendMessageW(a.hList, LVM_SETTEXTCOLOR, 0, (LPARAM)a.txt);
    SendMessageW(a.hList, LVM_SETTEXTBKCOLOR, 0, (LPARAM)a.card);
}

void setPage(int p) {
    a.page = p;
    ShowWindow(a.hList, p == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(a.hSearch, p == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(a.hSort, p == 1 ? SW_SHOW : SW_HIDE);
    InvalidateRect(a.hwnd, NULL, TRUE);
}

void layout() {
    RECT rc;
    GetClientRect(a.hwnd, &rc);
    a.W = rc.right;
    a.H = rc.bottom;
    R c = content();
    gSearch = { c.x, c.y, 238, 30 };
    gSort = { c.x + 250, c.y, 132, 30 };
    int tw = (int)(c.w * 0.70);
    gTable = { c.x, c.y + 42, tw, c.h - 42 };
    gDetail = { c.x + tw + 12, c.y + 42, c.w - tw - 12, c.h - 42 };
    int lw = (int)(c.w * 0.64);
    gLoanList = { c.x, c.y + 44, lw, c.h - 44 };
    gLoanSide = { c.x + lw + 12, c.y + 44, c.w - lw - 12, c.h - 44 };

    MoveWindow(a.hSearch, gSearch.x, gSearch.y, gSearch.w, gSearch.h, TRUE);
    MoveWindow(a.hSort, gSort.x, gSort.y, gSort.w, gSort.h, TRUE);
    MoveWindow(a.hList, gTable.x, gTable.y, gTable.w, gTable.h, TRUE);
}

void onClick(int id);

void rebuildHot() {
    a.hotN = 0;
    for (int i = 0; i < 7; ++i) addHot({ 10, 66 + i * 38, SIDE - 20, 34 }, NAV + i);
    addHot({ 10, a.H - 74, SIDE - 20, 30 }, ID_CMDS);
    addHot({ 10, a.H - 38, SIDE - 20, 30 }, ID_THEME);
    addHot({ a.W - 116, 12, 100, 32 }, ID_NEW);

    R c = content();
    switch (a.page) {
        case 1:
            addHot({ c.x + c.w - 92, c.y, 84, 30 }, ID_EXPORT);
            addHot({ gDetail.x + 14, gDetail.y + 218, gDetail.w - 28, 32 }, ID_EDIT);
            addHot({ gDetail.x + 14, gDetail.y + 256, gDetail.w - 28, 32 }, ID_DEL);
            addHot({ gDetail.x + 14, gDetail.y + 294, gDetail.w - 28, 32 }, ID_LEND);
            addHot({ gDetail.x + 14, gDetail.y + 332, gDetail.w - 28, 32 }, ID_BACK);
            break;
        case 2:
            addHot({ c.x, c.y, 108, 32 }, ID_LOAN_NEW);
            addHot({ c.x + 118, c.y, 108, 32 }, ID_LOAN_BACK);
            addHot({ c.x + c.w - 200, c.y, 100, 30 }, ID_EXPORT_LOANS);
            addHot({ c.x + c.w - 92, c.y, 84, 30 }, ID_EXPORT);
            for (int i = 0; i < 16 && gLoanList.y + 78 + i * 28 < gLoanList.y + gLoanList.h - 8; ++i)
                addHot({ gLoanList.x, gLoanList.y + 78 + i * 28, gLoanList.w, 28 }, ID_ROW + i);
            break;
        case 4:
            addHot({ c.x + c.w - 92, c.y, 84, 30 }, ID_CLEARLOG);
            break;
        case 5:
            addHot({ c.x + 18, c.y + 76, 160, 30 }, ID_SET_THEME);
            addHot({ c.x + 18, c.y + 128, 34, 30 }, ID_SEG_DOWN);
            addHot({ c.x + 58, c.y + 128, 34, 30 }, ID_SEG_UP);
            addHot({ c.x + 18, c.y + 178, 34, 30 }, ID_DAYS_DOWN);
            addHot({ c.x + 58, c.y + 178, 34, 30 }, ID_DAYS_UP);
            addHot({ c.x + 18, c.y + 250, 130, 32 }, ID_RELOAD);
            addHot({ c.x + 156, c.y + 250, 130, 32 }, ID_SAVE);
            addHot({ c.x + 294, c.y + 250, 130, 32 }, ID_EXPORT);
            addHot({ c.x + 432, c.y + 250, 130, 32 }, ID_CHECK);
            break;
        case 6:
            addHot({ c.x + 18, c.y + 150, 130, 32 }, ID_HELP_NEW);
            addHot({ c.x + 156, c.y + 150, 130, 32 }, ID_EXPORT);
            addHot({ c.x + 294, c.y + 150, 130, 32 }, ID_HELP_CMDS);
            break;
        default: break;
    }
}

// ---------- 绘制 ----------

void drawSide(HDC h) {
    rect(h, { 0, 0, SIDE, a.H }, a.side);
    rect(h, { SIDE - 1, 0, 1, a.H }, a.line);
    box(h, { 14, 14, 28, 28 }, a.accent, a.accent);
    text(h, 14, 14, 28, 28, "L", RGB(255, 255, 255), a.fb14, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    text(h, 50, 12, 120, 20, "LinkLib", a.txt, a.f16);
    text(h, 50, 32, 120, 14, "图书馆信息系统", a.dim, a.f12);

    for (int i = 0; i < 7; ++i) {
        R r = hotRect(NAV + i);
        bool on = (a.page == i);
        if (on) box(h, r, a.sideSel, a.sideSel);
        else if (a.hover == NAV + i) box(h, r, a.soft, a.soft);
        if (on) rect(h, { r.x + 2, r.y + 7, 3, r.h - 14 }, a.accent);
        text(h, r.x + 18, r.y, r.w - 22, r.h, PAGES[i],
             on ? a.accent : a.txt, on ? a.fb14 : a.f14);
    }
    text(h, 14, a.H - 96, SIDE - 28, 16, "SHORTCUTS", a.dim, a.f12);
    btn(h, ID_CMDS, a.dark ? "命令面板  Ctrl K" : "命令面板  Ctrl K");
    btn(h, ID_THEME, a.dark ? "切换浅色主题" : "切换深色主题");
}

void drawTop(HDC h) {
    rect(h, { SIDE, 0, a.W - SIDE, TOP }, a.card);
    rect(h, { SIDE, TOP - 1, a.W - SIDE, 1 }, a.line);
    text(h, SIDE + 22, 8, 260, 26, PAGES[a.page], a.txt, a.f16);
    text(h, SIDE + 90, 12, 300, 18, SUBS[a.page], a.dim, a.f12);

    std::ostringstream o;
    o << a.db.n << " 册 · " << a.db.freeN << " 空闲节点 · 索引 " << a.db.segN << " 段";
    R cap = { a.W - 340, 13, 210, 30 };
    box(h, cap, a.dark ? a.soft : RGB(238, 246, 255), a.line);
    text(h, cap.x + 4, cap.y, cap.w - 8, cap.h, o.str().c_str(),
         a.dark ? a.txt : a.accent, a.f12, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    btn(h, ID_NEW, "＋ 新增图书", true);
}

void kpi(HDC h, R r, const char* title, const std::string& v, const std::string& sub, bool blue = false) {
    box(h, r, a.card, a.line);
    text(h, r.x + 14, r.y + 12, r.w - 28, 16, title, a.dim, a.f12);
    text(h, r.x + 14, r.y + 32, r.w - 28, 34, v.c_str(), blue ? a.accent : a.txt, a.f22);
    text(h, r.x + 14, r.y + 68, r.w - 28, 16, sub.c_str(), a.dim, a.f12);
}

void bar(HDC h, int x, int y, int w, const char* name, int v, int total) {
    text(h, x, y, 66, 18, name, a.txt, a.f12);
    int bw = w - 120;
    box(h, { x + 68, y + 4, bw, 12 }, a.soft, a.soft);
    int fill = total ? (int)((double)v / total * bw) : 0;
    if (fill > 0) rect(h, { x + 68, y + 4, fill, 12 }, a.accent);
    text(h, x + 68 + bw + 8, y, 40, 18, num(v).c_str(), a.dim, a.f12);
}

void drawHome(HDC h) {
    R c = content();
    int cat[6], st[4];
    long long sum; int mx, mn;
    stats(cat, st, sum, mx, mn);
    int gap = 10, kw = (c.w - gap * 4) / 5;
    int ovTmp[64];
    int ovN = a.db.overdueList(ovTmp, 64, sysToday());
    std::ostringstream used, ovSub;
    used << a.db.n << "/" << MAXN;
    ovSub << "逾期 " << ovN << " 本";
    kpi(h, { c.x, c.y, kw, 92 }, "馆藏总数", num(a.db.n), "单链表节点数", true);
    kpi(h, { c.x + (kw + gap), c.y, kw, 92 }, "在馆", num(st[0]), "可直接借出");
    kpi(h, { c.x + (kw + gap) * 2, c.y, kw, 92 }, "借出", num(st[1]), ovSub.str(), ovN > 0);
    kpi(h, { c.x + (kw + gap) * 3, c.y, kw, 92 }, "注销", num(st[3]), "保留供审计");
    kpi(h, { c.x + (kw + gap) * 4, c.y, kw, 92 }, "节点池", used.str(), "空闲 " + num(a.db.freeN));

    int y2 = c.y + 104;
    int h2 = (c.h - 104 - 10) / 2;
    int lw = (int)(c.w * 0.58);
    R left = { c.x, y2, lw, h2 };
    R right = { c.x + lw + gap, y2, c.w - lw - gap, h2 };
    card(h, left, "链表状态", "HEAD / FREE / INDEX");
    std::ostringstream o;
    o << "head " << a.db.head << "     freeHead " << a.db.freeHead
      << "     顺序 " << (a.db.order == 0 ? "按编号" : a.db.order == 1 ? "按借阅次数" : "按入库日期")
      << (a.db.desc ? " 降序" : " 升序");
    text(h, left.x + 16, left.y + 58, left.w - 32, 20, o.str().c_str(), a.txt, a.mono);
    std::ostringstream o2;
    o2 << "分段索引 " << (a.db.idxOk ? "有效" : "失效") << "，每段 " << a.db.segLen
       << " 个节点，共 " << a.db.segN << " 段；主键查询用段首定位再段内顺序扫描。";
    text(h, left.x + 16, left.y + 84, left.w - 32, 40, o2.str().c_str(), a.dim, a.f14,
         DT_LEFT | DT_TOP | DT_WORDBREAK);
    for (int i = 0; i < 6; ++i)
        bar(h, left.x + 16, left.y + 134 + i * 24, left.w - 32, CATS[i], cat[i], a.db.n);

    card(h, right, "最近操作", "EVENTS");
    for (int i = 0; i < 8 && i < a.db.logN; ++i) {
        LogItem& it = a.db.logs[a.db.logN - 1 - i];
        int y = right.y + 56 + i * 26;
        box(h, { right.x + 14, y + 8, 5, 5 }, a.accent, a.accent);
        text(h, right.x + 26, y, right.w - 40, 22, it.text, a.txt, a.f12);
    }
    if (!a.db.logN) text(h, right.x + 16, right.y + 60, right.w - 32, 22, "还没有操作", a.dim, a.f14);

    int y3 = y2 + h2 + 10;
    int h3 = c.h - 104 - h2 - 10;
    R l3 = { c.x, y3, lw, h3 };
    R r3 = { c.x + lw + gap, y3, c.w - lw - gap, h3 };
    card(h, l3, "状态分布", "STATUS");
    for (int i = 0; i < 4; ++i)
        bar(h, l3.x + 16, l3.y + 58 + i * 26, l3.w - 32, STATES[i], st[i], a.db.n);
    std::ostringstream o3;
    o3 << "总借阅次数 " << sum << "    平均 " << (a.db.n ? sum / a.db.n : 0)
       << "    最高 " << (mx < 0 ? 0 : mx);
    text(h, l3.x + 16, l3.y + h3 - 34, l3.w - 32, 20, o3.str().c_str(), a.dim, a.f12);

    card(h, r3, "热门图书", "TOP BORROW");
    int top[5] = { -1, -1, -1, -1, -1 };
    int p = a.db.head;
    while (p != NIL) {
        for (int i = 0; i < 5; ++i) {
            if (top[i] == NIL || a.db.pool[p].b.cnt > a.db.pool[top[i]].b.cnt) {
                for (int j = 4; j > i; --j) top[j] = top[j - 1];
                top[i] = p;
                break;
            }
        }
        p = a.db.pool[p].next;
    }
    for (int i = 0; i < 5; ++i) {
        if (top[i] == NIL || top[i] < 0) continue;
        int y = r3.y + 56 + i * 26;
        std::ostringstream s;
        s << (i + 1) << ". " << a.db.pool[top[i]].b.title;
        text(h, r3.x + 16, y, r3.w - 70, 22, s.str().c_str(), a.txt, a.f12);
        text(h, r3.x + r3.w - 56, y, 40, 22, num(a.db.pool[top[i]].b.cnt).c_str(),
             a.accent, a.f12, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

void drawBooks(HDC h) {
    R c = content();
    text(h, gSort.x + gSort.w + 12, c.y, 300, 30, "输入书名或编号，即时筛选", a.dim, a.f12);
    btn(h, ID_EXPORT, "导出 CSV");

    card(h, gDetail, "选中图书", "DETAIL");
    int p = a.sel;
    if (p == NIL || p < 0 || p >= MAXN) {
        text(h, gDetail.x + 16, gDetail.y + 62, gDetail.w - 32, 24,
             "在左侧表格点一行查看详情", a.dim, a.f14);
    } else {
        Book& b = a.db.pool[p].b;
        const char* lab[6] = { "编号", "书名", "类别", "状态", "借阅次数", "入库日期" };
        std::string val[6] = { num(b.id), b.title, catOf(b.cat), statusOf(b.state),
                               num(b.cnt), num(b.date) };
        for (int i = 0; i < 6; ++i) {
            int y = gDetail.y + 58 + i * 25;
            text(h, gDetail.x + 16, y, 80, 22, lab[i], a.dim, a.f12);
            text(h, gDetail.x + 96, y, gDetail.w - 112, 22, val[i].c_str(), a.txt, a.f14);
        }
        std::ostringstream o;
        o << "游标 " << p << "  →  next " << a.db.pool[p].next;
        text(h, gDetail.x + 16, gDetail.y + 210, gDetail.w - 32, 20, o.str().c_str(),
             a.dim, a.mono);
    }
    btn(h, ID_EDIT, "编辑这本书");
    btn(h, ID_DEL, "删除");
    btn(h, ID_LEND, "登记借出");
    btn(h, ID_BACK, "登记归还");
    text(h, gDetail.x + 14, gDetail.y + gDetail.h - 26, gDetail.w - 28, 20,
         "点列头排序 · 双击行编辑 · Ctrl+N 新增", a.dim, a.f12);
}

void drawLoans(HDC h) {
    btn(h, ID_LOAN_NEW, "＋ 登记借出");
    btn(h, ID_LOAN_BACK, "归还选中");
    btn(h, ID_EXPORT_LOANS, "导出借阅"); 
    btn(h, ID_EXPORT, "导出书目"); 
    card(h, gLoanList, "借还记录", "LOANS");
    const char* head[5] = { "学号", "书号", "借出日期", "归还日期", "状态" };
    int cw[5] = { 100, 100, 110, 110, 110 };
    int x = gLoanList.x + 14;
    for (int i = 0; i < 5; ++i) {
        text(h, x, gLoanList.y + 52, cw[i], 18, head[i], a.dim, a.f12);
        x += cw[i];
    }
    rect(h, { gLoanList.x + 14, gLoanList.y + 74, gLoanList.w - 28, 1 }, a.line);

    int shown[16], k = 0, q = a.db.lhead;
    int td = sysToday();
    while (q != NIL && k < 16) { shown[k++] = q; q = a.db.loans[q].next; }
    for (int i = 0; i < k; ++i) {
        R r = hotRect(ID_ROW + i);
        if (r.w <= 0 || r.y + r.h > gLoanList.y + gLoanList.h - 4) break;
        int t = shown[i];
        if (t == a.selLoan) box(h, r, a.sideSel, a.sideSel);
        else if (a.hover == ID_ROW + i) box(h, r, a.soft, a.soft);
        int od = a.db.overdueDays(t, td);
        std::string f[5] = {
            num(a.db.loans[t].sid), num(a.db.loans[t].bid), num(a.db.loans[t].out),
            a.db.loans[t].back ? num(a.db.loans[t].back) : "—",
            a.db.loans[t].back ? "已归还" : (od ? "逾期 " + num(od) + " 天" : "借出中")
        };
        x = r.x + 14;
        for (int c = 0; c < 5; ++c) {
            COLORREF col = a.txt;
            if (c == 4 && od) col = a.warn;
            else if (c == 4 && !a.db.loans[t].back) col = a.accent;
            text(h, x, r.y, cw[c], r.h, f[c].c_str(), col, a.f12);
            x += cw[c];
        }
    }
    if (!k) text(h, gLoanList.x + 16, gLoanList.y + 90, 300, 22, "还没有借还记录", a.dim, a.f14);

    card(h, gLoanSide, "怎么用", "HELP");
    const char* tips[] = {
        "1. 点「登记借出」，填学号、书号和日期。",
        "2. 借出后图书状态自动变为「借出」，",
        "   借阅次数 +1，记录挂到第二条链表。",
        "3. 选一行再点「归还选中」即可归还。",
        "",
        "借期默认 30 天（设置页可改），超期未还",
        "会标红显示「逾期 N 天」。",
        "有逾期未还的学号暂时不能继续借书，",
        "把所有逾期图书归还后自动恢复借阅。",
        "",
        "借阅记录按学号升序链接，与图书主链",
        "通过书号关联。"
    };
    for (int i = 0; i < (int)(sizeof(tips) / sizeof(tips[0])); ++i)
        text(h, gLoanSide.x + 16, gLoanSide.y + 58 + i * 24, gLoanSide.w - 32, 22,
             tips[i], a.dim, a.f14);
}

void drawStats(HDC h) {
    R c = content();
    int cat[6], st[4];
    long long sum; int mx, mn;
    stats(cat, st, sum, mx, mn);
    int td = sysToday();
    int ovList[64];
    int ovN = a.db.overdueList(ovList, 64, td);
    int gap = 10, kw = (c.w - gap * 4) / 5;
    char rbuf[32];
    snprintf(rbuf, sizeof(rbuf), "%.1f%%", a.db.n ? (double)st[0] * 100 / a.db.n : 0.0);
    std::ostringstream rate;
    rate << rbuf;
    kpi(h, { c.x, c.y, kw, 92 }, "总借阅次数", num(sum), "全部图书累加", true);
    kpi(h, { c.x + kw + gap, c.y, kw, 92 }, "平均借阅", num(a.db.n ? sum / a.db.n : 0), "每册");
    kpi(h, { c.x + (kw + gap) * 2, c.y, kw, 92 }, "最高 / 最低",
        num(mx < 0 ? 0 : mx) + " / " + num(mn), "单册借阅次数");
    kpi(h, { c.x + (kw + gap) * 3, c.y, kw, 92 }, "在馆率", rate.str(), "在馆 / 总数");
    kpi(h, { c.x + (kw + gap) * 4, c.y, kw, 92 }, "逾期未还", num(ovN),
        "借期 " + num(a.db.loanDays) + " 天", ovN > 0);

    int y = c.y + 104, hh = c.h - 104;
    int hw = (hh - gap) / 2;
    int half = (c.w - gap) / 2;
    R lt = { c.x, y, half, hw };
    R rt = { c.x + half + gap, y, c.w - half - gap, hw };
    R lb = { c.x, y + hw + gap, half, hh - hw - gap };
    R rb = { c.x + half + gap, y + hw + gap, c.w - half - gap, hh - hw - gap };

    card(h, lt, "分类分布", "CATEGORY");
    for (int i = 0; i < 6; ++i)
        bar(h, lt.x + 16, lt.y + 60 + i * 28, lt.w - 32, CATS[i], cat[i], a.db.n);

    card(h, rt, "近 6 个月借出量", "MONTH WINDOW");
    int ym[6], mv[6];
    int mc = a.db.monthWindow(ym, mv, 6, td);
    int mxv = 1;
    for (int i = 0; i < mc; ++i) if (mv[i] > mxv) mxv = mv[i];
    int baseY = rt.y + rt.h - 38;
    int maxBarH = rt.h - 98;
    if (maxBarH < 36) maxBarH = 36;
    int slot = (rt.w - 32) / (mc > 0 ? mc : 1);
    int bw = slot * 2 / 3;
    if (bw < 12) bw = 12;
    rect(h, { rt.x + 16, baseY, rt.w - 32, 1 }, a.line);
    for (int i = 0; i < mc; ++i) {
        int idx = mc - 1 - i;   // 左旧右新
        int x = rt.x + 16 + i * slot;
        int bh = (int)((double)mv[idx] / mxv * maxBarH);
        if (mv[idx] > 0 && bh < 3) bh = 3;
        if (bh > 0) rect(h, { x + (slot - bw) / 2, baseY - bh, bw, bh }, a.accent);
        std::ostringstream mlabel, vlabel;
        mlabel << ym[idx] % 100 << "月";
        vlabel << mv[idx];
        text(h, x, baseY + 4, slot, 18, mlabel.str().c_str(), a.dim, a.f12,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(h, x, baseY - bh - 20, slot, 18, vlabel.str().c_str(), a.txt, a.f12,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    card(h, lb, "状态分布", "STATUS");
    for (int i = 0; i < 4; ++i)
        bar(h, lb.x + 16, lb.y + 58 + i * 28, lb.w - 32, STATES[i], st[i], a.db.n);
    text(h, lb.x + 16, lb.y + lb.h - 30, lb.w - 32, 20,
         ("累计借阅记录 " + num(a.db.ln) + " 条（含已归还）").c_str(), a.dim, a.f12);

    card(h, rb, "逾期未还清单", "OVERDUE");
    int rows = (rb.h - 84) / 24;
    if (rows > 8) rows = 8;
    if (rows < 1) rows = 1;
    if (!ovN) {
        text(h, rb.x + 16, rb.y + 62, rb.w - 32, 24,
             "目前没有逾期未还记录", a.dim, a.f14);
    } else {
        int cx[4] = { 16, 96, 176, 286 };
        const char* hd[4] = { "学号", "书号", "借出日期", "逾期" };
        for (int k = 0; k < 4; ++k)
            text(h, rb.x + cx[k], rb.y + 56, 100, 18, hd[k], a.dim, a.f12);
        rect(h, { rb.x + 16, rb.y + 76, rb.w - 32, 1 }, a.line);
        for (int i = 0; i < rows && i < ovN; ++i) {
            int q = ovList[i];
            std::string f[4] = {
                num(a.db.loans[q].sid), num(a.db.loans[q].bid),
                num(a.db.loans[q].out), "+" + num(a.db.overdueDays(q, td)) + " 天"
            };
            for (int k = 0; k < 4; ++k)
                text(h, rb.x + cx[k], rb.y + 82 + i * 24, 100, 22, f[k].c_str(), a.warn, a.f12);
        }
        if (ovN > rows) {
            text(h, rb.x + 16, rb.y + rb.h - 26, rb.w - 32, 20,
                 ("还有 " + num(ovN - rows) + " 条…").c_str(), a.dim, a.f12);
        }
    }
}

void drawLogs(HDC h) {
    R c = content();
    btn(h, ID_CLEARLOG, "清空");
    card(h, c, "操作日志", "每一步都会写进 data/ops.log");
    int max = (c.h - 70) / 26;
    for (int i = 0; i < max && i < a.db.logN; ++i) {
        LogItem& it = a.db.logs[a.db.logN - 1 - i];
        int y = c.y + 58 + i * 26;
        if (i % 2 == 0) rect(h, { c.x + 12, y, c.w - 24, 26 }, a.soft);
        std::ostringstream o;
        o << "#" << it.seq;
        text(h, c.x + 20, y, 50, 26, o.str().c_str(), a.dim, a.mono);
        text(h, c.x + 76, y, c.w - 100, 26, it.text, a.txt, a.f14);
    }
    if (!a.db.logN) text(h, c.x + 20, c.y + 58, c.w - 40, 24, "还没有操作", a.dim, a.f14);
}

void drawSettings(HDC h) {
    R c = content();
    card(h, c, "设置", "改完立刻生效，退出时自动保存");
    text(h, c.x + 18, c.y + 60, 120, 24, "界面主题", a.txt, a.f14);
    btn(h, ID_SET_THEME, a.dark ? "切换浅色主题" : "切换深色主题");
    text(h, c.x + 18, c.y + 106, 120, 24, "索引段长", a.txt, a.f14);
    btn(h, ID_SEG_DOWN, "−");
    btn(h, ID_SEG_UP, "＋");
    std::ostringstream o;
    o << "每 " << a.db.segLen << " 个节点一段，当前 " << a.db.segN << " 段"
      << (a.db.idxOk ? "（有效）" : "（失效）");
    text(h, c.x + 104, c.y + 128, 400, 30, o.str().c_str(), a.dim, a.f14);
    text(h, c.x + 18, c.y + 156, 120, 24, "借期天数", a.txt, a.f14);
    btn(h, ID_DAYS_DOWN, "−");
    btn(h, ID_DAYS_UP, "＋");
    text(h, c.x + 104, c.y + 178, 400, 30,
         ("允许借 " + num(a.db.loanDays) + " 天，超期未还禁止继续借书").c_str(), a.dim, a.f14);
    std::ostringstream f;
    f << "数据文件：" << a.db.path;
    text(h, c.x + 18, c.y + 224, c.w - 36, 22, f.str().c_str(), a.dim, a.f12);
    btn(h, ID_RELOAD, "重新载入");
    btn(h, ID_SAVE, "立即保存");
    btn(h, ID_EXPORT, "导出 CSV");
    btn(h, ID_CHECK, "运行自检");

    const char* tip[] = {
        "自检会检查：主链无环、节点守恒（主链 + 空闲链 = 2048）、",
        "编号唯一且升序、索引段对应真实节点。",
        "",
        "保存用临时文件 + 校验行 + 替换，磁盘上不存 next 下标，",
        "下次打开时按编号重新串成单链表。"
    };
    for (int i = 0; i < 5; ++i)
        text(h, c.x + 18, c.y + 304 + i * 24, c.w - 36, 22, tip[i], a.dim, a.f14);
}

void drawHelp(HDC h) {
    R c = content();
    int gap = 10, kw = (c.w - gap * 2) / 3;
    const char* t[3] = { "1 · 找书", "2 · 改数据", "3 · 出结果" };
    const char* d[3] = {
        "进「书目」页，在搜索框输入书名或编号，表格立刻筛选；点列头可以换排序。",
        "选中一行看详情，用「编辑」「删除」「登记借出」等按钮；或 Ctrl+N 直接新增。",
        "「统计」页看分布与指标，「日志」页看每步操作，右上角可导出 CSV。"
    };
    for (int i = 0; i < 3; ++i) {
        R r = { c.x + i * (kw + gap), c.y, kw, 128 };
        card(h, r, t[i], "");
        text(h, r.x + 14, r.y + 44, r.w - 28, 76, d[i], a.txt, a.f14,
             DT_LEFT | DT_TOP | DT_WORDBREAK);
    }
    btn(h, ID_HELP_NEW, "新增图书");
    btn(h, ID_EXPORT, "导出 CSV");
    btn(h, ID_HELP_CMDS, "命令面板");

    R r = { c.x, c.y + 200, c.w, c.h - 200 };
    card(h, r, "快捷键与说明", "SHORTCUTS");
    const char* keys[] = {
        "Ctrl K      命令面板，输入名字跳到任意页面或操作",
        "Ctrl N      新增图书（表单填写，不用记命令）",
        "Ctrl F      跳到搜索框",
        "Delete      删除当前选中的图书",
        "F1          打开本页",
        "双击行      编辑这本书",
        "",
        "数据是游标式单链表：pool 数组存节点，next 存下一个下标，",
        "head 是主链头，freeHead 是空闲链头；删除的节点回收复用。",
        "书目页表格最后两列就是节点游标和 next，方便讲解指针变化。",
        "分段索引默认每段 45 个节点，增删时自动维护；自检还会核对段首递增。",
        "借期默认 30 天（设置页可调）；有逾期未还的学号不能再借书，",
        "还清所有逾期图书后自动恢复借阅。统计页看月度借出量与逾期清单。",
        "",
        "所有操作都会写进 data/ops.log，退出时自动保存书目到 data/books.csv。"
    };
    for (int i = 0; i < (int)(sizeof(keys) / sizeof(keys[0])); ++i)
        text(h, r.x + 18, r.y + 56 + i * 26, r.w - 36, 24, keys[i],
             i < 6 ? a.txt : a.dim, i < 6 ? a.mono : a.f14);
}

void drawAll(HDC h) {
    rebuildHot();
    rect(h, { 0, 0, a.W, a.H }, a.bg);
    drawSide(h);
    drawTop(h);
    switch (a.page) {
        case 0: drawHome(h); break;
        case 1: drawBooks(h); break;
        case 2: drawLoans(h); break;
        case 3: drawStats(h); break;
        case 4: drawLogs(h); break;
        case 5: drawSettings(h); break;
        case 6: drawHelp(h); break;
        default: break;
    }
}

// ---------- 表单 ----------

struct Field {
    const char* label;
    int kind;               // 0 输入框 1 下拉
    char value[128];
};

struct Form {
    HWND hwnd;
    HWND ctl[6];
    Field f[6];
    int n;
    bool ok;
    const char* title;
} fm;

void readForm() {
    for (int i = 0; i < fm.n; ++i) {
        if (fm.f[i].kind == 1) {
            int k = (int)SendMessageW(fm.ctl[i], CB_GETCURSEL, 0, 0);
            if (k < 0) k = 0;
            std::wstring w(64, L'\0');
            GetWindowTextW(fm.ctl[i], &w[0], 64);
            std::string s = toU(w.c_str());
            snprintf(fm.f[i].value, sizeof(fm.f[i].value), "%d %s", k, s.c_str());
        } else {
            std::string s = editText(fm.ctl[i]);
            strncpy(fm.f[i].value, s.c_str(), 127);
            fm.f[i].value[127] = 0;
        }
    }
}

void closeForm(bool ok) {
    if (ok) readForm();
    fm.ok = ok;
    DestroyWindow(fm.hwnd);
}

// 表单控件共用一个画刷，随主题重建，避免每次回调都泄漏一个 GDI 对象
static HBRUSH formBrush = NULL;
static COLORREF formBrushColor = CLR_INVALID;

static HBRUSH getFormBrush() {
    if (formBrushColor != a.card) {
        if (formBrush) DeleteObject(formBrush);
        formBrush = CreateSolidBrush(a.card);
        formBrushColor = a.card;
    }
    return formBrush;
}

LRESULT CALLBACK formProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC h = BeginPaint(hwnd, &ps);
            rect(h, { 0, 0, 450, 440 }, a.bg);
            text(h, 20, 14, 410, 26, fm.title, a.txt, a.f16);
            rect(h, { 20, 46, 410, 1 }, a.line);
            for (int i = 0; i < fm.n; ++i) {
                text(h, 22, 66 + i * 56, 400, 18, fm.f[i].label, a.dim, a.f12);
            }
            box(h, { 226, 396, 100, 32 }, a.accent, a.accent);
            text(h, 226, 396, 100, 32, "保存", RGB(255, 255, 255), a.fb14,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            box(h, { 336, 396, 94, 32 }, a.card, a.line);
            text(h, 336, 396, 94, 32, "取消", a.txt, a.fb14,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC: {
            HDC h = (HDC)wp;
            SetBkColor(h, a.card);
            SetTextColor(h, a.txt);
            return (LRESULT)getFormBrush();
        }
        case WM_LBUTTONUP: {
            int x = LOWORD(lp), y = HIWORD(lp);
            if (x >= 226 && x < 326 && y >= 396 && y < 428) { closeForm(true); return 0; }
            if (x >= 336 && x < 430 && y >= 396 && y < 428) { closeForm(false); return 0; }
            break;
        }
        case WM_DESTROY:
            fm.hwnd = NULL;
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool showForm(const char* title, Field* f, int n) {
    memset(&fm, 0, sizeof(fm));
    fm.title = title;
    fm.n = n;
    for (int i = 0; i < n; ++i) fm.f[i] = f[i];
    std::wstring t = toW(title);
    HWND h = CreateWindowExW(0, L"LinkLibForm", t.c_str(),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, 466, 476,
                             a.hwnd, NULL, GetModuleHandleW(NULL), NULL);
    if (!h) return false;
    // 居中
    RECT pr;
    GetWindowRect(a.hwnd, &pr);
    SetWindowPos(h, NULL, pr.left + (pr.right - pr.left - 466) / 2,
                 pr.top + (pr.bottom - pr.top - 476) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    for (int i = 0; i < n; ++i) {
        std::wstring v = toW(f[i].value);
        if (f[i].kind == 0) {
            fm.ctl[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", v.c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                22, 86 + i * 56, 406, 28, h, NULL, GetModuleHandleW(NULL), NULL);
        } else {
            fm.ctl[i] = CreateWindowExW(0, L"COMBOBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                22, 86 + i * 56, 406, 120, h, NULL, GetModuleHandleW(NULL), NULL);
            const char* opts[6] = { 0, 0, 0, 0, 0, 0 };
            int cnt = 0;
            if (strcmp(f[i].label, "类别") == 0) {
                static const char* cs[6] = { "A 文学", "B 理工", "C 经管", "D 艺术", "E 历史", "F 其他" };
                for (int k = 0; k < 6; ++k) opts[k] = cs[k];
                cnt = 6;
            } else {
                static const char* ss[4] = { "0 在馆", "1 借出", "2 预约", "3 注销" };
                for (int k = 0; k < 4; ++k) opts[k] = ss[k];
                cnt = 4;
            }
            for (int k = 0; k < cnt; ++k) {
                std::wstring o = toW(opts[k]);
                SendMessageW(fm.ctl[i], CB_ADDSTRING, 0, (LPARAM)o.c_str());
            }
            int sel = atoi(f[i].value);
            SendMessageW(fm.ctl[i], CB_SETCURSEL, sel, 0);
        }
        SendMessageW(fm.ctl[i], WM_SETFONT, (WPARAM)a.f14, TRUE);
    }
    fm.hwnd = h;
    EnableWindow(a.hwnd, FALSE);
    ShowWindow(h, SW_SHOW);
    SetFocus(fm.ctl[0]);
    MSG msg;
    while (fm.hwnd && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_ESCAPE) { closeForm(false); break; }
            if (msg.wParam == VK_RETURN) { closeForm(true); break; }
        }
        if (IsDialogMessageW(h, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(a.hwnd, TRUE);
    SetForegroundWindow(a.hwnd);
    if (fm.ok) {
        for (int i = 0; i < n; ++i) f[i] = fm.f[i];   // 把填好的值带回去
    }
    return fm.ok;
}

// ---------- 命令面板 ----------

const char* CMD_NAME[12] = {
    "概览", "书目", "借阅", "统计", "日志", "设置", "帮助",
    "新增图书", "导出 CSV", "切换主题", "运行自检", "使用说明"
};
const int CMD_ID[12] = {
    NAV + 0, NAV + 1, NAV + 2, NAV + 3, NAV + 4, NAV + 5, NAV + 6,
    ID_NEW, ID_EXPORT, ID_THEME, ID_CHECK, NAV + 6
};

struct Pal { HWND hwnd, edit; int ids[12], n, pick; } pal;

void filterPalette();

LRESULT CALLBACK palProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC h = BeginPaint(hwnd, &ps);
            rect(h, { 0, 0, 420, 330 }, a.bg);
            for (int i = 0; i < pal.n; ++i) {
                int y = 54 + i * 32;
                box(h, { 14, y, 392, 30 }, a.card, a.line);
                text(h, 28, y, 360, 30, CMD_NAME[pal.ids[i]], a.txt, a.f14);
            }
            if (!pal.n) text(h, 28, 60, 360, 24, "没有匹配的命令", a.dim, a.f14);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONUP: {
            int x = LOWORD(lp), y = HIWORD(lp);
            int k = (y - 54) / 32;
            if (x >= 14 && x < 406 && k >= 0 && k < pal.n) {
                pal.pick = CMD_ID[pal.ids[k]];
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_DESTROY:
            pal.hwnd = NULL;
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void filterPalette() {
    std::string q = low(editText(pal.edit));
    pal.n = 0;
    for (int i = 0; i < 12; ++i) {
        if (q.empty() || low(std::string(CMD_NAME[i])).find(q) != std::string::npos)
            pal.ids[pal.n++] = i;
    }
    InvalidateRect(pal.hwnd, NULL, TRUE);
}

void showPalette() {
    memset(&pal, 0, sizeof(pal));
    pal.pick = -1;
    HWND h = CreateWindowExW(0, L"LinkLibPal", L"命令面板",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 436, 370, a.hwnd, NULL, GetModuleHandleW(NULL), NULL);
    if (!h) return;
    RECT pr;
    GetWindowRect(a.hwnd, &pr);
    SetWindowPos(h, NULL, pr.left + (pr.right - pr.left - 420) / 2,
                 pr.top + 90, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    pal.edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        14, 14, 392, 28, h, NULL, GetModuleHandleW(NULL), NULL);
    SendMessageW(pal.edit, WM_SETFONT, (WPARAM)a.f14, TRUE);
    pal.hwnd = h;
    filterPalette();
    EnableWindow(a.hwnd, FALSE);
    ShowWindow(h, SW_SHOW);
    SetFocus(pal.edit);
    MSG msg;
    while (pal.hwnd && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_ESCAPE) { DestroyWindow(h); break; }
            if (msg.wParam == VK_RETURN) {
                if (pal.n) pal.pick = CMD_ID[pal.ids[0]];
                DestroyWindow(h);
                break;
            }
        }
        if (IsDialogMessageW(h, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (msg.message == WM_COMMAND && HIWORD(msg.wParam) == EN_CHANGE) filterPalette();
    }
    EnableWindow(a.hwnd, TRUE);
    SetForegroundWindow(a.hwnd);
    if (pal.pick >= 0) onClick(pal.pick);
}

// ---------- 操作 ----------

void msg(const char* s) {
    MessageBoxW(a.hwnd, toW(s).c_str(), L"LinkLib", MB_OK | MB_ICONINFORMATION);
}

bool ask(const char* s) {
    return MessageBoxW(a.hwnd, toW(s).c_str(), L"确认", MB_OKCANCEL | MB_ICONQUESTION) == IDOK;
}

void redraw() {
    refreshList();
    InvalidateRect(a.hwnd, NULL, TRUE);
}

int nextId() {
    int mx = 1000000, p = a.db.head;
    while (p != NIL) {
        if (a.db.pool[p].b.id > mx) mx = a.db.pool[p].b.id;
        p = a.db.pool[p].next;
    }
    return mx + 1;
}

void makeFields(Field* f, const Book* b) {
    memset(f, 0, sizeof(Field) * 6);
    const char* lab[6] = { "编号", "书名", "类别", "状态", "借阅次数", "入库日期" };
    for (int i = 0; i < 6; ++i) { f[i].label = lab[i]; f[i].kind = (i == 2 || i == 3) ? 1 : 0; }
    if (b) {
        snprintf(f[0].value, 128, "%d", b->id);
        snprintf(f[1].value, 128, "%s", b->title);
        snprintf(f[2].value, 128, "%d", b->cat - 'A');
        snprintf(f[3].value, 128, "%d", b->state);
        snprintf(f[4].value, 128, "%d", b->cnt);
        snprintf(f[5].value, 128, "%d", b->date);
    } else {
        snprintf(f[0].value, 128, "%d", nextId());
        strncpy(f[2].value, "0", 127);
        strncpy(f[3].value, "0", 127);
        strncpy(f[4].value, "0", 127);
        snprintf(f[5].value, sizeof(f[5].value), "%d", sysToday());
    }
}

// 表单校验：只认纯数字，免得 atoi 把字母当成 0 存进去
bool fieldsToBook(const Field* f, Book& b) {
    memset(&b, 0, sizeof(b));
    if (!validation::parseId(f[0].value, b.id)) { msg("编号要填 1～9 位正整数"); return false; }
    if (!f[1].value[0]) { msg("书名不能为空"); return false; }
    if (strlen(f[4].value) > 6 || !validation::parseDigits(f[4].value, b.cnt) || b.cnt > 100000) {
        msg("借阅次数要填 0～100000 的整数");
        return false;
    }
    if (!validation::parseDate(f[5].value, b.date)) {
        msg("入库日期须为 2000～2100 年间的真实日期，格式为 YYYYMMDD");
        return false;
    }
    strncpy(b.title, f[1].value, 63);
    b.title[63] = 0;
    int k = atoi(f[2].value);
    b.cat = (char)('A' + (k >= 0 && k < 6 ? k : 0));
    k = atoi(f[3].value);
    b.state = (k >= 0 && k < 4 ? k : 0);
    return true;
}

void doNew() {
    Field f[6];
    makeFields(f, 0);
    if (!showForm("新增图书", f, 6)) return;
    Book b;
    if (!fieldsToBook(f, b)) return;
    if (a.db.find(b.id) != NIL || a.db.loanOf(b.id) != NIL) {
        msg("书号已被书目或未还记录占用，请换一个");
        return;
    }
    int r = a.db.add(b);
    if (r < 0) { msg(r == -1 ? "编号已存在，请换一个" : "节点池满了，先删几本再试"); return; }
    std::ostringstream o;
    o << "新增《" << b.title << "》 #" << b.id;
    logLine(o.str());
    a.sel = r;
    setPage(1);
    redraw();
}

void doEdit() {
    if (a.sel == NIL || a.sel < 0 || a.sel >= MAXN) { msg("先在表格里选一本书"); return; }
    Book old = a.db.pool[a.sel].b;
    Field f[6];
    makeFields(f, &old);
    if (!showForm("编辑图书", f, 6)) return;
    Book b;
    if (!fieldsToBook(f, b)) return;
    int q = a.db.loanOf(old.id);
    if (q != NIL && b.id != old.id) { msg("图书未归还，不能修改书号"); return; }
    if (q != NIL && b.date > a.db.loans[q].out) { msg("入库日期不能晚于借出日期"); return; }
    if (b.id != old.id && a.db.loanOf(b.id) != NIL) { msg("新书号已有未还记录"); return; }
    if (!a.db.edit(old.id, b)) { msg("保存失败：编号已被别的书占用"); return; }
    logLine("修改 #" + num(b.id));
    redraw();
}

void doDel() {
    if (a.sel == NIL || a.sel < 0 || a.sel >= MAXN) { msg("先在表格里选一本书"); return; }
    Book b = a.db.pool[a.sel].b;
    std::ostringstream o;
    o << "确定删除《" << b.title << "》？";
    if (!ask(o.str().c_str())) return;
    int r = a.db.del(b.id);
    if (r == 1) {
        logLine("删除 #" + num(b.id));
        a.sel = NIL;
        redraw();
    } else {
        msg(r == -1 ? "这本书当前是「借出」状态，请先登记归还再删除" : "没找到这本书，可能已被删除");
    }
}

// 借出和归还共用格式校验，分别指出需要修正的字段。
bool parseLoanFields(const Field* f, int& sid, int& bid, int& date) {
    if (!validation::parseId(f[0].value, sid)) { msg("学号要填 1～9 位正整数，只能使用数字 0～9"); return false; }
    if (!validation::parseId(f[1].value, bid)) { msg("书号要填 1～9 位正整数，只能使用数字 0～9"); return false; }
    if (!validation::parseDate(f[2].value, date)) {
        msg("日期须为 2000～2100 年间的真实日期，格式为 YYYYMMDD，例如 20240229");
        return false;
    }
    return true;
}

void doLend() {
    Field f[3];
    memset(f, 0, sizeof(f));
    f[0].label = "学号"; f[1].label = "书号"; f[2].label = "日期（YYYYMMDD）";
    snprintf(f[2].value, sizeof(f[2].value), "%d", sysToday());
    if (a.sel != NIL && a.sel >= 0 && a.sel < MAXN)
        snprintf(f[1].value, 128, "%d", a.db.pool[a.sel].b.id);
    if (!showForm("登记借出", f, 3)) return;
    int sid, bid, d;
    if (!parseLoanFields(f, sid, bid, d)) return;
    int p = a.db.find(bid);
    if (p == NIL) { msg("未找到该书号，请检查书号"); return; }
    if (d < a.db.pool[p].b.date) { msg("借出日期不能早于入库日期"); return; }
    if (a.db.loanOf(bid) != NIL) { msg("这本书已有未归还的记录"); return; }
    int r = a.db.lend(sid, bid, d);
    if (r == -5) {
        int q[64];
        int k = a.db.overdueList(q, 64, d);
        int mine = 0;
        for (int i = 0; i < k; ++i)
            if (a.db.loans[q[i]].sid == sid) ++mine;
        std::ostringstream o;
        o << "学号 " << sid << " 目前无法继续借书：\n"
          << "有 " << mine << " 本逾期未还（借期 " << a.db.loanDays << " 天）。\n"
          << "请先归还全部逾期图书，归还后才能重新借阅。";
        MessageBoxW(a.hwnd, toW(o.str().c_str()).c_str(), L"无法借书", MB_OK | MB_ICONWARNING);
        return;
    }
    if (r < 0) {
        const char* e[] = { "没有这本书", "这本书当前不可借出（需状态为在馆）",
                            "同一本书已借给该学生", "借阅池满了" };
        msg(e[-r - 1]);
        return;
    }
    std::ostringstream o;
    o << "借出 #" << bid << " 给 " << sid;
    logLine(o.str());
    redraw();
}

void doReturn() {
    Field f[3];
    memset(f, 0, sizeof(f));
    f[0].label = "学号"; f[1].label = "书号"; f[2].label = "归还日期（YYYYMMDD）";
    snprintf(f[2].value, sizeof(f[2].value), "%d", sysToday());
    if (a.page == 2 && a.selLoan >= 0 && a.selLoan < MAXLOAN) {
        snprintf(f[0].value, 128, "%d", a.db.loans[a.selLoan].sid);
        snprintf(f[1].value, 128, "%d", a.db.loans[a.selLoan].bid);
    } else if (a.sel != NIL && a.sel >= 0 && a.sel < MAXN) {
        snprintf(f[1].value, 128, "%d", a.db.pool[a.sel].b.id);
        int q = a.db.loanOf(a.db.pool[a.sel].b.id);
        if (q != NIL) snprintf(f[0].value, 128, "%d", a.db.loans[q].sid);
    }
    if (!showForm("登记归还", f, 3)) return;
    int sid, bid, d;
    if (!parseLoanFields(f, sid, bid, d)) return;
    int q = a.db.loanOf(bid);
    if (q == NIL) { msg("该书号没有未归还的记录"); return; }
    if (a.db.loans[q].sid != sid) { msg("学号与这本书的借阅记录不符"); return; }
    if (d < a.db.loans[q].out) { msg("归还日期不能早于借出日期"); return; }
    if (!a.db.giveBack(sid, bid, d)) { msg("没找到未归还的记录，检查学号和书号"); return; }
    std::ostringstream o;
    o << "归还 #" << bid << " 由 " << sid;
    logLine(o.str());
    a.selLoan = NIL;
    redraw();
}

void doExport() {
    wchar_t buf[MAX_PATH];
    buf[0] = 0;
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = a.hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"CSV 文件 (*.csv)\0*.csv\0所有文件\0*.*\0";
    ofn.lpstrTitle = L"导出书目到 CSV";
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT;
    if (!GetSaveFileNameW(&ofn)) return;
    std::string p = toU(buf);
    if (a.db.save(p.c_str())) {
        logLine("导出到 " + p);
        msg("导出成功");
    } else {
        msg("导出失败：路径不可写或文件正被别的程序占用");
    }
}

void doExportLoans() {
    wchar_t buf[MAX_PATH];
    buf[0] = 0;
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = a.hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"CSV 文件 (*.csv)\0*.csv\0所有文件\0*.*\0";
    ofn.lpstrTitle = L"导出借阅记录到 CSV";
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT;
    if (!GetSaveFileNameW(&ofn)) return;
    std::string p = toU(buf);
    if (a.db.saveLoans(p.c_str())) {
        logLine("导出借阅记录到 " + p);
        msg("导出成功");
    } else {
        msg("导出失败：路径不可写或文件正被别的程序占用");
    }
}

std::string loadFailText() {
    if (a.db.loadErr == 1) return "数据文件条数对不上 #CHK，已载入能解析的行";
    if (a.db.loadErr == 2) return "数据文件编号之和对不上 #CHK，已载入能解析的行";
    return "数据文件校验失败，只载入了能解析的行";
}

void doReload() {
    if (!ask("重新载入会丢弃未保存的修改，继续？")) return;
    bool ok, lok;
    {
        char path[260];
        memcpy(path, a.db.path, sizeof(path));
        a.db.init(path);
        ok = a.db.load();
        lok = a.db.loadLoans();
    }
    loadOps();
    a.sel = NIL;
    a.selLoan = NIL;
    redraw();
    if (!ok) msg(loadFailText().c_str());
    else msg(lok ? "载入完成" : "借阅记录校验失败，借链已清空");
}

void doCheck() {
    bool ok = a.db.check();
    logLine(ok ? "自检通过" : "自检失败");
    msg(ok ? "自检通过：主链无环、节点守恒、编号与段首索引都正常"
           : "自检失败：链表、节点计数或段首索引异常");
}

void onClick(int id) {
    if (id >= NAV && id < NAV + 7) { setPage(id - NAV); return; }
    switch (id) {
        case ID_NEW:
        case ID_HELP_NEW:  doNew(); break;
        case ID_EDIT:      doEdit(); break;
        case ID_DEL:       doDel(); break;
        case ID_LEND:
        case ID_LOAN_NEW:  doLend(); break;
        case ID_BACK:
        case ID_LOAN_BACK: doReturn(); break;
        case ID_EXPORT:       doExport(); break;
        case ID_EXPORT_LOANS: doExportLoans(); break;
        case ID_RELOAD:       doReload(); break;
        case ID_SAVE:
            if (a.db.save() && a.db.saveLoans()) { logLine("手动保存"); msg("已保存"); }
            else msg("保存失败");
            break;
        case ID_CHECK:     doCheck(); break;
        case ID_CLEARLOG:
            if (ask("清空操作日志？")) {
                a.db.logN = 0;
                remove("data/ops.log");
                InvalidateRect(a.hwnd, NULL, TRUE);
            }
            break;
        case ID_THEME:
        case ID_SET_THEME:
            a.dark = !a.dark;
            colors();
            applyListColors();
            logLine(a.dark ? "切换深色主题" : "切换浅色主题");
            redraw();
            break;
        case ID_CMDS:
        case ID_HELP_CMDS: showPalette(); break;
        case ID_SEG_UP:
            a.db.segLen += 5;
            if (a.db.segLen > 100) a.db.segLen = 100;
            a.db.rebuildIdx();
            logLine("段长改为 " + num(a.db.segLen));
            InvalidateRect(a.hwnd, NULL, TRUE);
            break;
        case ID_SEG_DOWN:
            a.db.segLen -= 5;
            if (a.db.segLen < 5) a.db.segLen = 5;
            a.db.rebuildIdx();
            logLine("段长改为 " + num(a.db.segLen));
            InvalidateRect(a.hwnd, NULL, TRUE);
            break;
        case ID_DAYS_UP:
        case ID_DAYS_DOWN:
            a.db.loanDays += (id == ID_DAYS_UP ? 5 : -5);
            if (a.db.loanDays > 180) a.db.loanDays = 180;
            if (a.db.loanDays < 10) a.db.loanDays = 10;
            logLine("借期改为 " + num(a.db.loanDays) + " 天");
            InvalidateRect(a.hwnd, NULL, TRUE);
            break;
        default:
            if (id >= ID_ROW && id < ID_ROW + 16) {
                int k = id - ID_ROW, q = a.db.lhead, i = 0;
                while (q != NIL && i < k) { q = a.db.loans[q].next; ++i; }
                a.selLoan = q;
                InvalidateRect(a.hwnd, NULL, TRUE);
            }
            break;
    }
}

// ---------- 主窗口 ----------

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            a.hwnd = hwnd;
            HINSTANCE hi = GetModuleHandleW(NULL);
            a.hList = CreateWindowExW(WS_EX_CLIENTEDGE, L"SysListView32", L"",
                WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                0, 0, 10, 10, hwnd, (HMENU)1001, hi, NULL);
            const wchar_t* cols[8] = { L"编号", L"书名", L"类别", L"状态", L"借阅次数", L"入库日期", L"游标", L"next" };
            int cw[8] = { 84, 190, 52, 52, 72, 84, 48, 48 };
            for (int i = 0; i < 8; ++i) {
                LVCOLUMNW c;
                ZeroMemory(&c, sizeof(c));
                c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
                c.iSubItem = i;
                c.cx = cw[i];
                c.pszText = const_cast<LPWSTR>(cols[i]);
                SendMessageW(a.hList, LVM_INSERTCOLUMNW, i, (LPARAM)&c);
            }
            SendMessageW(a.hList, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
            SendMessageW(a.hList, WM_SETFONT, (WPARAM)a.f14, TRUE);
            a.hSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL,
                0, 0, 10, 10, hwnd, (HMENU)1002, hi, NULL);
            a.hSort = CreateWindowExW(0, L"COMBOBOX", L"",
                WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST,
                0, 0, 10, 10, hwnd, (HMENU)1003, hi, NULL);
            const wchar_t* s[3] = { L"按编号", L"按借阅次数", L"按入库日期" };
            for (int i = 0; i < 3; ++i)
                SendMessageW(a.hSort, CB_ADDSTRING, 0, (LPARAM)s[i]);
            SendMessageW(a.hSort, CB_SETCURSEL, 0, 0);
            SendMessageW(a.hSearch, WM_SETFONT, (WPARAM)a.f14, TRUE);
            SendMessageW(a.hSort, WM_SETFONT, (WPARAM)a.f14, TRUE);
            return 0;
        }
        case WM_SIZE:
            layout();
            rebuildHot();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC h = BeginPaint(hwnd, &ps);
            HDC mem = CreateCompatibleDC(h);
            HBITMAP bm = CreateCompatibleBitmap(h, a.W, a.H);
            HGDIOBJ old = SelectObject(mem, bm);
            drawAll(mem);
            BitBlt(h, 0, 0, a.W, a.H, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bm);
            DeleteDC(mem);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int id = hit(LOWORD(lp), HIWORD(lp));
            if (id) onClick(id);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int id = hit(LOWORD(lp), HIWORD(lp));
            if (id != a.hover) { a.hover = id; InvalidateRect(hwnd, NULL, TRUE); }
            return 0;
        }
        case WM_COMMAND:
            if (HIWORD(wp) == EN_CHANGE && (HWND)lp == a.hSearch) { refreshList(); return 0; }
            if (HIWORD(wp) == CBN_SELCHANGE && (HWND)lp == a.hSort) {
                int k = (int)SendMessageW(a.hSort, CB_GETCURSEL, 0, 0);
                a.db.sortBy(k, k != 0);
                logLine("排序：" + std::string(k == 0 ? "编号" : k == 1 ? "借阅次数" : "入库日期"));
                redraw();
                return 0;
            }
            return 0;
        case WM_NOTIFY: {
            LPNMHDR nh = (LPNMHDR)lp;
            if (nh->hwndFrom == a.hList) {
                if (nh->code == NM_CUSTOMDRAW) {
                    LPNMLVCUSTOMDRAW cd = (LPNMLVCUSTOMDRAW)lp;
                    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                    if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                        cd->clrText = a.txt;
                        cd->clrTextBk = a.card;
                        return CDRF_NEWFONT;
                    }
                    return CDRF_DODEFAULT;
                }
                if (nh->code == LVN_ITEMCHANGED) {
                    NMLISTVIEW* v = (NMLISTVIEW*)lp;
                    if (v->uNewState & LVIS_SELECTED) a.sel = (int)v->lParam;
                    InvalidateRect(hwnd, NULL, TRUE);
                    return 0;
                }
                if (nh->code == LVN_COLUMNCLICK) {
                    NMLISTVIEW* v = (NMLISTVIEW*)lp;
                    int c = v->iSubItem;
                    a.db.sortBy(c == 4 ? 1 : c == 5 ? 2 : 0, c == 4 || c == 5);
                    logLine("点列头排序");
                    redraw();
                    return 0;
                }
                if (nh->code == NM_DBLCLK) { doEdit(); return 0; }
            }
            HWND hdr = (HWND)SendMessageW(a.hList, LVM_GETHEADER, 0, 0);
            if (nh->hwndFrom == hdr && nh->code == NM_CUSTOMDRAW) {
                LPNMCUSTOMDRAW cd = (LPNMCUSTOMDRAW)lp;
                if (cd->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
                    SetTextColor(cd->hdc, a.dim);
                    SetBkColor(cd->hdc, a.card);
                    return CDRF_NEWFONT;
                }
            }
            return 0;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)wp;
            SetBkColor(dc, a.card);
            SetTextColor(dc, a.txt);
            return (LRESULT)CreateSolidBrush(a.card);
        }
        case WM_CLOSE:
            a.db.save();
            a.db.saveLoans();
            logLine("退出保存");
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int runApp(HINSTANCE hi) {
    INITCOMMONCONTROLSEX icc;
    ZeroMemory(&icc, sizeof(icc));
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    memset(&a, 0, sizeof(a));
    a.sel = NIL;
    a.selLoan = NIL;
    colors();
    a.f12 = font(12);
    a.f14 = font(14);
    a.f16 = font(16);
    a.f22 = font(22);
    a.fb14 = font(14, true);
    a.mono = font(13, false, L"Consolas");

    a.db.init("data/books.csv");
    bool loaded = a.db.load();
    bool loansOk = a.db.loadLoans();
    loadOps();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hi;
    wc.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"LinkLibMain";
    RegisterClassExW(&wc);

    WNDCLASSEXW fc;
    ZeroMemory(&fc, sizeof(fc));
    fc.cbSize = sizeof(fc);
    fc.lpfnWndProc = formProc;
    fc.hInstance = hi;
    fc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    fc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    fc.lpszClassName = L"LinkLibForm";
    RegisterClassExW(&fc);

    WNDCLASSEXW pc;
    ZeroMemory(&pc, sizeof(pc));
    pc.cbSize = sizeof(pc);
    pc.lpfnWndProc = palProc;
    pc.hInstance = hi;
    pc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    pc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    pc.lpszClassName = L"LinkLibPal";
    RegisterClassExW(&pc);

    HWND h = CreateWindowExW(0, L"LinkLibMain", L"LinkLib  ·  图书馆信息系统",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1180, 780, NULL, NULL, hi, NULL);
    if (!h) return 1;
    ShowWindow(h, SW_SHOWDEFAULT);
    UpdateWindow(h);
    layout();
    setPage(0);
    applyListColors();
    refreshList();
    if (!loaded) {
        msg(loadFailText().c_str());
    } else if (!loansOk) {
        msg("借阅记录校验失败，借链已清空");
    } else {
        // 借阅到期 / 逾期提醒
        int today = sysToday();
        int ovN = 0, upN = 0;
        int ovQ[3], upQ[3];   // 各记前 3 条详情
        for (int q = a.db.lhead; q != NIL; q = a.db.loans[q].next) {
            if (a.db.loans[q].back) continue;
            if (dateDays(a.db.loans[q].out) == 0) continue;
            if (a.db.overdueDays(q, today) > 0) {
                if (ovN < 3) ovQ[ovN] = q;
                ++ovN;
            } else {
                int spent = dateDays(today) - dateDays(a.db.loans[q].out);
                int remain = a.db.loanDays - spent;
                if (remain >= 0 && remain <= 3) {
                    if (upN < 3) upQ[upN] = q;
                    ++upN;
                }
            }
        }
        if (ovN > 0 || upN > 0) {
            std::ostringstream o;
            if (ovN > 0) {
                o << "已逾期 " << ovN << " 本：\n";
                int lim = ovN < 3 ? ovN : 3;
                for (int i = 0; i < lim; ++i) {
                    int q = ovQ[i];
                    o << "  书#" << a.db.loans[q].bid
                      << "  学号 " << a.db.loans[q].sid
                      << "  逾期 " << a.db.overdueDays(q, today) << " 天\n";
                }
                if (ovN > 3) o << "  … 还有 " << (ovN - 3) << " 本\n";
                o << "\n";
            }
            if (upN > 0) {
                o << "3 天内到期 " << upN << " 本：\n";
                int lim = upN < 3 ? upN : 3;
                for (int i = 0; i < lim; ++i) {
                    int q = upQ[i];
                    int remain = a.db.loanDays -
                                 (dateDays(today) - dateDays(a.db.loans[q].out));
                    o << "  书#" << a.db.loans[q].bid
                      << "  学号 " << a.db.loans[q].sid << "  ";
                    if (remain == 0) o << "今天到期\n";
                    else o << "还剩 " << remain << " 天\n";
                }
                if (upN > 3) o << "  … 还有 " << (upN - 3) << " 本\n";
            }
            o << "\n请到「借阅」页处理。";
            MessageBoxW(a.hwnd, toW(o.str().c_str()).c_str(),
                        L"LinkLib · 借阅提醒",
                        MB_OK | (ovN > 0 ? MB_ICONWARNING : MB_ICONINFORMATION));
        }
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (ctrl && msg.wParam == 'K') { showPalette(); continue; }
            if (ctrl && msg.wParam == 'N') { doNew(); continue; }
            if (ctrl && msg.wParam == 'F') { setPage(1); SetFocus(a.hSearch); continue; }
            if (msg.wParam == VK_F1) { setPage(6); continue; }
            if (msg.wParam == VK_DELETE && a.page == 1 && GetFocus() != a.hSearch) { doDel(); continue; }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (formBrush) DeleteObject(formBrush);
    DeleteObject(a.f12);
    DeleteObject(a.f14);
    DeleteObject(a.f16);
    DeleteObject(a.f22);
    DeleteObject(a.fb14);
    DeleteObject(a.mono);
    return 0;
}

