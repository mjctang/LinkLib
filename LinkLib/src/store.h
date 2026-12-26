#pragma once

const int MAXN = 2048;
const int MAXLOAN = 512;
const int MAXSEG = 256;
const int MAXLOG = 4096;
const int NIL = -1;

struct Book {
    int id;
    char title[64];
    char cat;
    int state;      // 0 鍦ㄩ 1 鍊熷嚭 2 棰勭害 3 娉ㄩ攢
    int cnt;
    int date;
};

struct Node {
    Book b;
    int next;
};

struct Loan {
    int sid, bid, out, back, next;
};

struct LogItem {
    int seq;
    char text[160];
};

int dateDays(int d);   // YYYYMMDD 杞垚杩炵画澶╂暟锛屾柟渚跨畻鍊熸湡

class Store {
public:
    Node pool[MAXN];
    Loan loans[MAXLOAN];
    LogItem logs[MAXLOG];
    int head, freeHead, n, freeN;
    int lhead, lfree, ln;
    int logN;
    int loadErr;    // 0 姝ｅ父 1 鏉℃暟涓嶇 2 鏍￠獙鍜屼笉绗?    int seg[MAXSEG], segN, segLen;
    bool idxOk;
    int order;
    bool desc;
    int loanDays;   // 鍊熸湡澶╂暟锛岄粯璁?30
    char path[260];

    void init(const char* csv);
    void seed();
    bool load();
    bool save(const char* csv = 0);
    bool loadLoans();
    bool saveLoans(const char* csv = 0);
    void addLog(const char* s);

    int find(int id);
    int add(const Book& b);
    int del(int id);
    bool edit(int id, const Book& b);
    void sortBy(int key, bool desc);
    void rebuildIdx();
    int locate(int id);

    int lend(int sid, int bid, int date);
    int giveBack(int sid, int bid, int date);
    int loanOf(int bid);
    int overdueDays(int q, int today);
    bool hasOverdue(int sid, int today);
    int overdueList(int outQ[], int cap, int today);
    int monthWindow(int ym[], int val[], int cap, int today);
    bool check();

private:
    int take();
    void give(int p);
    int ltake();
    void lgive(int p);
    int cmp(const Book& a, const Book& b, int key);
};
