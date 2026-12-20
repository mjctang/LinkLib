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

class Store {
public:
    Node pool[MAXN];
    Loan loans[MAXLOAN];
    LogItem logs[MAXLOG];
    int head, freeHead, n, freeN;
    int lhead, lfree, ln;
    int logN;
    int seg[MAXSEG], segN, segLen;
    bool idxOk;
    int order;
    bool desc;
    char path[260];

    void init(const char* csv);
    void seed();
    bool load();
    bool save(const char* csv = 0);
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
    bool check();

private:
    int take();
    void give(int p);
    int ltake();
    void lgive(int p);
    int cmp(const Book& a, const Book& b, int key);
};
