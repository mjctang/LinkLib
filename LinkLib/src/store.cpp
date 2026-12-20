#include "store.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

static int split(const std::string& s, char ch, std::string out[], int cap) {
    int n = 0;
    size_t p = 0;
    while (n < cap) {
        size_t q = s.find(ch, p);
        if (q == std::string::npos) { out[n++] = s.substr(p); break; }
        out[n++] = s.substr(p, q - p);
        p = q + 1;
    }
    return n;
}

static void cp(char* dst, const std::string& s) {
    size_t k = s.size() < 63 ? s.size() : 63;
    memcpy(dst, s.c_str(), k);
    dst[k] = 0;
}

static bool parseLine(const std::string& line, Book& b) {
    std::string f[6];
    if (split(line, ',', f, 6) < 6) return false;
    memset(&b, 0, sizeof(b));
    b.id = atoi(f[0].c_str());
    cp(b.title, f[1]);
    b.cat = f[2].empty() ? 'A' : f[2][0];
    b.state = atoi(f[3].c_str());
    b.cnt = atoi(f[4].c_str());
    b.date = atoi(f[5].c_str());
    return b.id > 0 && b.title[0] != 0;
}

static std::string lineOf(const Book& b) {
    std::ostringstream o;
    o << b.id << ',' << b.title << ',' << b.cat << ',' << b.state << ','
      << b.cnt << ',' << b.date;
    return o.str();
}

int Store::take() {
    if (freeHead == NIL) return NIL;
    int p = freeHead;
    freeHead = pool[p].next;
    --freeN;
    return p;
}

void Store::give(int p) {
    pool[p].next = freeHead;
    freeHead = p;
    ++freeN;
}

int Store::ltake() {
    if (lfree == NIL) return NIL;
    int p = lfree;
    lfree = loans[p].next;
    return p;
}

void Store::lgive(int p) {
    loans[p].next = lfree;
    lfree = p;
}

int Store::cmp(const Book& a, const Book& b, int key) {
    int x, y;
    if (key == 1) { x = a.cnt; y = b.cnt; }
    else if (key == 2) { x = a.date; y = b.date; }
    else { x = a.id; y = b.id; }
    if (x != y) return x < y ? -1 : 1;
    if (a.id != b.id) return a.id < b.id ? -1 : 1;
    return 0;
}

void Store::init(const char* csv) {
    memset(pool, 0, sizeof(pool));
    memset(loans, 0, sizeof(loans));
    memset(logs, 0, sizeof(logs));
    for (int i = 0; i < MAXN; ++i) pool[i].next = i + 1;
    pool[MAXN - 1].next = NIL;
    for (int i = 0; i < MAXLOAN; ++i) loans[i].next = i + 1;
    loans[MAXLOAN - 1].next = NIL;
    head = NIL;
    freeHead = 0;
    n = 0;
    freeN = MAXN;
    lhead = NIL;
    lfree = 0;
    ln = 0;
    logN = 0;
    segN = 0;
    segLen = 20;
    idxOk = false;
    order = 0;
    desc = false;
    memset(path, 0, sizeof(path));
    strncpy(path, csv ? csv : "data/books.csv", 259);
}

void Store::addLog(const char* s) {
    if (logN >= MAXLOG) {
        for (int i = 1; i < MAXLOG; ++i) logs[i - 1] = logs[i];
        --logN;
    }
    LogItem& it = logs[logN];
    it.seq = logN + 1;
    memset(it.text, 0, sizeof(it.text));
    strncpy(it.text, s, 159);
    ++logN;
}

void Store::seed() {
    const char* row[] = {
        "1000001,Data Structures,C,0,12,20230115",
        "1000002,Algorithm Design,C,0,8,20230220",
        "1000003,Modern Physics,B,0,5,20230312",
        "1000004,Chinese Literature,A,0,17,20230408",
        "1000005,World History,E,0,6,20230519",
        "1000006,Art and Design,D,0,3,20230621",
        "1000007,Microeconomics,C,0,9,20230704",
        "1000008,Discrete Mathematics,B,0,14,20230816"
    };
    for (int i = 0; i < 8; ++i) {
        Book b;
        if (parseLine(row[i], b)) add(b);
    }
    rebuildIdx();
}

bool Store::load() {
    std::ifstream in(path);
    if (!in) { seed(); return true; }
    std::string line;
    int got = 0, want = -1;
    long long sum = 0, chk = -1;
    while (std::getline(in, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        if (line.empty()) continue;
        if (line.compare(0, 5, "#CHK ") == 0) {
            std::string f[3];
            if (split(line.substr(5), ' ', f, 3) >= 2) { want = atoi(f[0].c_str()); chk = atoll(f[1].c_str()); }
            continue;
        }
        if (line[0] == '#') continue;
        Book b;
        if (!parseLine(line, b)) continue;
        sum += b.id;
        if (add(b) >= 0) ++got;
    }
    if (want >= 0 && (want != got || chk != sum)) return false;   // 校验行不对就当坏文件
    rebuildIdx();
    addLog("载入数据");
    return true;
}

bool Store::save(const char* csv) {
    const char* f = csv ? csv : path;
    std::string tmp = std::string(f) + ".tmp";
    std::ofstream out(tmp.c_str(), std::ios::trunc);
    if (!out) return false;
    out << "# id,title,cat,state,cnt,date\n";
    long long sum = 0;
    int p = head;
    while (p != NIL) {
        out << lineOf(pool[p].b) << "\n";
        sum += pool[p].b.id;
        p = pool[p].next;
    }
    out << "#CHK " << n << " " << sum << "\n";
    out.close();
    std::remove(f);
    return std::rename(tmp.c_str(), f) == 0;
}

void Store::rebuildIdx() {
    segN = 0;
    int p = head, k = 0;
    while (p != NIL && segN < MAXSEG) {
        if (k % segLen == 0) seg[segN++] = p;
        ++k;
        p = pool[p].next;
    }
    idxOk = (order == 0 && !desc);
}

int Store::locate(int id) {
    if (segN == 0) return head;
    int best = 0;
    for (int i = 1; i < segN; ++i) {
        if (pool[seg[i]].b.id <= id) best = i;
        else break;
    }
    return seg[best];
}

int Store::find(int id) {
    int p = (order == 0 && idxOk && segN > 0) ? locate(id) : head;
    bool asc = (order == 0 && !desc);
    while (p != NIL) {
        if (pool[p].b.id == id) return p;
        if (asc && pool[p].b.id > id) break;
        p = pool[p].next;
    }
    return NIL;
}

int Store::add(const Book& b) {
    if (b.id <= 0 || find(b.id) != NIL) return -1;
    int t = take();
    if (t == NIL) return -2;
    pool[t].b = b;
    int* link = &head;
    while (*link != NIL) {
        int c = cmp(b, pool[*link].b, order);
        // 链上这个节点该排在 b 前面才继续往后找
        bool go = desc ? c < 0 : c > 0;
        if (!go) break;
        link = &pool[*link].next;
    }
    // 先连后断
    pool[t].next = *link;
    *link = t;
    ++n;
    idxOk = false;
    return t;
}

int Store::del(int id) {
    int p = find(id);
    if (p == NIL) return 0;
    if (pool[p].b.state == 1) return -1;    // 借出去的不能删
    int* link = &head;
    while (*link != NIL && *link != p) link = &pool[*link].next;
    if (*link == NIL) return 0;
    *link = pool[p].next;
    give(p);
    --n;
    idxOk = false;
    return 1;
}

bool Store::edit(int id, const Book& b) {
    int p = find(id);
    if (p == NIL) return false;
    if (b.id != id && find(b.id) != NIL) return false;
    Book old = pool[p].b;
    pool[p].b = b;
    bool moved = (order == 0 && old.id != b.id) ||
                 (order == 1 && old.cnt != b.cnt) ||
                 (order == 2 && old.date != b.date);
    if (moved) sortBy(order, desc);
    return true;
}

void Store::sortBy(int key, bool down) {
    int p = head, nh = NIL;
    head = NIL;
    n = 0;
    while (p != NIL) {
        int nx = pool[p].next;
        int* link = &nh;
        while (*link != NIL) {
            int c = cmp(pool[p].b, pool[*link].b, key);
            bool go = down ? c < 0 : c > 0;
            if (!go) break;
            link = &pool[*link].next;
        }
        pool[p].next = *link;
        *link = p;
        ++n;
        p = nx;
    }
    head = nh;
    order = key;
    desc = down;
    rebuildIdx();
}

int Store::lend(int sid, int bid, int date) {
    int p = find(bid);
    if (p == NIL) return -1;
    if (pool[p].b.state != 0) return -2;
    int q = lhead;
    while (q != NIL) {
        if (loans[q].sid == sid && loans[q].bid == bid && loans[q].back == 0) return -3;
        q = loans[q].next;
    }
    int t = ltake();
    if (t == NIL) return -4;
    loans[t].sid = sid;
    loans[t].bid = bid;
    loans[t].out = date;
    loans[t].back = 0;
    int* link = &lhead;
    while (*link != NIL && loans[*link].sid <= sid) link = &loans[*link].next;
    loans[t].next = *link;
    *link = t;
    ++ln;
    pool[p].b.state = 1;
    ++pool[p].b.cnt;
    if (order == 1) sortBy(1, desc);
    return t;
}

int Store::giveBack(int sid, int bid, int date) {
    int q = lhead;
    while (q != NIL) {
        if (loans[q].sid == sid && loans[q].bid == bid && loans[q].back == 0) {
            loans[q].back = date;
            int p = find(bid);
            if (p != NIL) pool[p].b.state = 0;
            return 1;
        }
        q = loans[q].next;
    }
    return 0;
}

int Store::loanOf(int bid) {
    int q = lhead;
    while (q != NIL) {
        if (loans[q].bid == bid && loans[q].back == 0) return q;
        q = loans[q].next;
    }
    return NIL;
}

bool Store::check() {
    bool seen[MAXN];
    memset(seen, 0, sizeof(seen));
    int p = head, cnt = 0, last = -1;
    while (p != NIL) {
        if (p < 0 || p >= MAXN || seen[p]) return false;
        seen[p] = true;
        int id = pool[p].b.id;
        if (order == 0 && !desc && id <= last) return false;
        last = id;
        ++cnt;
        p = pool[p].next;
    }
    if (cnt != n) return false;
    int f = freeHead, fc = 0;
    while (f != NIL) {
        if (f < 0 || f >= MAXN || seen[f]) return false;
        seen[f] = true;
        ++fc;
        f = pool[f].next;
    }
    if (fc != freeN || fc + cnt != MAXN) return false;
    if (idxOk && segN > 0) {
        for (int i = 0; i < segN; ++i)
            if (seg[i] < 0 || seg[i] >= MAXN || !seen[seg[i]]) return false;
    }
    return true;
}
