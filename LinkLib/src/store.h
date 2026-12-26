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
    int state;      // 0 在馆 1 借出 2 预约 3 注销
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

int dateDays(int d);   // YYYYMMDD 转成连续天数，方便算借期

class Store {
public:
    Node pool[MAXN];
    Loan loans[MAXLOAN];
    LogItem logs[MAXLOG];
    int head, freeHead, n, freeN;
    int lhead, lfree, ln;
    int logN;
    int loadErr;    // 0 正常 1 条数不符 2 校验和不符
    int seg[MAXSEG], segN, segLen;
    bool idxOk;
    int order;
    bool desc;
    int loanDays;   // 借期天数，默认 30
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
