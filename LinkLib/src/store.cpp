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

static bool leap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

// YYYYMMDD 杞繛缁ぉ鏁帮紝闂板勾鎸夋湀澶╂暟琛ワ紝鏃ユ湡闈炴硶杩斿洖 0
int dateDays(int d) {
    int y = d / 10000, m = (d / 100) % 100, day = d % 100;
    static const int md[13] = { 0,31,28,31,30,31,30,31,31,30,31,30,31 };
    if (y < 1900 || y > 2500 || m < 1 || m > 12) return 0;
    if (day < 1 || day > md[m] + (m == 2 && leap(y) ? 1 : 0)) return 0;
    int n = day;
    for (int i = 1900; i < y; ++i) n += leap(i) ? 366 : 365;
    for (int i = 1; i < m; ++i) n += md[i] + (i == 2 && leap(y) ? 1 : 0);
    return n;
}

// 鎺掑簭姣旇緝锛氫富閿?+ 缂栧彿鍏滃簳锛屼繚璇佹棤閲嶅閿?static int cmpKey(const Book& a, const Book& b, int key) {
    int x, y;
    if (key == 1) { x = a.cnt; y = b.cnt; }
    else if (key == 2) { x = a.date; y = b.date; }
    else { x = a.id; y = b.id; }
    if (x != y) return x < y ? -1 : 1;
    if (a.id != b.id) return a.id < b.id ? -1 : 1;
    return 0;
}

// 娈甸琛ㄤ簩鍒嗭紝杩斿洖鏈€鍚庝竴涓?id <= 鐩爣鐨勬鍙?static int segFind(const Store& s, int id) {
    if (s.segN == 0) return -1;
    if (s.segN <= 8) {
        int best = -1;
        for (int i = 0; i < s.segN; ++i) {
            if (s.pool[s.seg[i]].b.id <= id) best = i;
            else break;
        }
        return best;
    }
    int lo = 0, hi = s.segN - 1, best = -1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        if (s.pool[s.seg[mid]].b.id <= id) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    return best;
}

// 鎵炬棣?seg[best] 鍦ㄩ摼涓婄殑鐪熷疄鍓嶉┍锛屾渶澶氳蛋涓€娈?static int segPrev(const Store& s, int best) {
    if (best <= 0) return NIL;
    int prev = s.seg[best - 1];
    int p = s.pool[prev].next;
    while (p != NIL && p != s.seg[best]) { prev = p; p = s.pool[p].next; }
    return p == s.seg[best] ? prev : NIL;
}

// 鏂板鑺傜偣鍚庡閲忕淮鎶ゆ棣栬〃锛氭澶暱灏变粠涓棿瑁備竴娈?static void segInsert(Store& s, int p) {
    if (!s.idxOk) return;
    if (s.segN == 0) { s.seg[0] = p; s.segN = 1; return; }
    int best = 0;
    if (s.pool[p].b.id < s.pool[s.seg[0]].b.id) s.seg[0] = p;
    else best = segFind(s, s.pool[p].b.id);
    if (best < 0) best = 0;
    int stop = (best + 1 < s.segN) ? s.seg[best + 1] : NIL;
    int len = 0;
    for (int q = s.seg[best]; q != NIL && q != stop; q = s.pool[q].next) ++len;
    if (len > 2 * s.segLen && s.segN < MAXSEG) {
        int mid = s.seg[best];
        for (int k = 0; k < s.segLen && mid != NIL; ++k) mid = s.pool[mid].next;
        if (mid != NIL && mid != stop) {
            for (int i = s.segN; i > best + 1; --i) s.seg[i] = s.seg[i - 1];
            s.seg[best + 1] = mid;
            ++s.segN;
        }
    }
}

// 鍒犻櫎鑺傜偣鍚庡閲忕淮鎶ゆ棣栬〃锛氭棣栬鍒犲氨鎹㈠叾鍚庣户锛屽苟鍘绘帀閲嶅悎娈?static void segErase(Store& s, int p, int nx) {
    if (!s.idxOk || s.segN == 0) return;
    if (s.seg[0] == p) {
        if (nx == NIL) { s.segN = 0; return; }
        s.seg[0] = nx;
    } else {
        int best = segFind(s, s.pool[p].b.id);
        if (best > 0 && s.seg[best] == p) {
            if (nx == NIL || (best + 1 < s.segN && s.seg[best + 1] == nx)) {
                for (int i = best; i + 1 < s.segN; ++i) s.seg[i] = s.seg[i + 1];
                --s.segN;
            } else s.seg[best] = nx;
        }
    }
    for (int i = 0; i + 1 < s.segN; ) {
        if (s.seg[i] == s.seg[i + 1]) {
            for (int j = i + 1; j + 1 < s.segN; ++j) s.seg[j] = s.seg[j + 1];
            --s.segN;
        } else ++i;
    }
}

// 鎸夌紪鍙锋壘鑺傜偣鍙婂叾鐪熷疄鍓嶉┍锛岀储寮曟湁鏁堟椂鍙煡鐩搁偦涓ゆ
static int findPrevIdx(Store& s, int id, int& prev) {
    int p;
    if (s.order == 0 && s.idxOk && s.segN > 0) {
        int best = segFind(s, id);
        if (best < 0) return NIL;
        if (best > 0) { prev = segPrev(s, best); p = s.seg[best]; }
        else { prev = NIL; p = s.head; }
    } else { prev = NIL; p = s.head; }
    bool asc = (s.order == 0 && !s.desc);
    while (p != NIL) {
        if (s.pool[p].b.id == id) return p;
        if (asc && s.pool[p].b.id > id) return NIL;
        prev = p;
        p = s.pool[p].next;
    }
    return NIL;
}

// 鍙尓涓€涓妭鐐瑰埌鏂板簭浣嶇疆锛屽叾浣欒妭鐐瑰拰 next 鍏崇郴涓嶅姩
static void moveNode(Store& s, int p, int key, bool down) {
    int* link = &s.head;
    while (*link != NIL && *link != p) link = &s.pool[*link].next;
    if (*link == NIL) return;
    *link = s.pool[p].next;
    int* pos = &s.head;
    while (*pos != NIL) {
        int c = cmpKey(s.pool[p].b, s.pool[*pos].b, key);
        bool go = down ? c < 0 : c > 0;
        if (!go) break;
        pos = &s.pool[*pos].next;
    }
    s.pool[p].next = *pos;
    *pos = p;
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

// 鍊熼槄璁板綍璺熶功鐩斁鍚屼竴涓洰褰曪紝鏂囦欢鍚嶅浐瀹?loans.csv
static std::string loansPathOf(const char* csv) {
    std::string p(csv ? csv : "data/books.csv");
    size_t s = p.find_last_of("/\\");
    if (s == std::string::npos) return "loans.csv";
    return p.substr(0, s + 1) + "loans.csv";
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
    return cmpKey(a, b, key);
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
    loadErr = 0;
    segN = 0;
    segLen = 45;    // 绾?sqrt(2048)
    idxOk = false;
    order = 0;
    desc = false;
    loanDays = 30;  // 榛樿鍊熸湡 30 澶?    memset(path, 0, sizeof(path));
    strncpy(path, csv ? csv : "data/books.csv", 259);
}

void Store::addLog(const char* s) {
    if (logN >= MAXLOG) {
        int drop = 64;
        memmove(logs, logs + drop, sizeof(LogItem) * (MAXLOG - drop));
        logN = MAXLOG - drop;
        for (int i = 0; i < logN; ++i) logs[i].seq = i + 1;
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
    loadErr = 0;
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
    if (want >= 0 && (want != got || chk != sum)) {
        loadErr = (want != got) ? 1 : 2;
        return false;   // 鏍￠獙琛屼笉瀵瑰氨褰撳潖鏂囦欢
    }
    rebuildIdx();
    addLog("杞藉叆鏁版嵁");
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

bool Store::loadLoans() {
    while (lhead != NIL) {
        int nx = loans[lhead].next;
        loans[lhead].next = lfree;
        lfree = lhead;
        lhead = nx;
    }
    ln = 0;
    std::ifstream in(loansPathOf(path).c_str());
    if (!in) return true;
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
        std::string f[4];
        if (split(line, ',', f, 4) < 4) continue;
        int sid = atoi(f[0].c_str()), bid = atoi(f[1].c_str());
        int outDate = atoi(f[2].c_str()), backDate = atoi(f[3].c_str());
        if (sid <= 0 || bid <= 0 || outDate <= 0) continue;
        int t = ltake();
        if (t == NIL) break;
        loans[t].sid = sid;
        loans[t].bid = bid;
        loans[t].out = outDate;
        loans[t].back = backDate;
        int* link = &lhead;
        while (*link != NIL && loans[*link].sid <= sid) link = &loans[*link].next;
        loans[t].next = *link;
        *link = t;
        ++ln;
        ++got;
        sum += sid;
    }
    if (want >= 0 && (want != got || chk != sum)) return false;
    return true;
}

bool Store::saveLoans(const char* csv) {
    std::string f = loansPathOf(csv ? csv : path);
    std::string tmp = f + ".tmp";
    std::ofstream out(tmp.c_str(), std::ios::trunc);
    if (!out) return false;
    out << "# sid,bid,out,back\n";
    long long sum = 0;
    int q = lhead;
    while (q != NIL) {
        out << loans[q].sid << ',' << loans[q].bid << ',' << loans[q].out
            << ',' << loans[q].back << "\n";
        sum += loans[q].sid;
        q = loans[q].next;
    }
    out << "#CHK " << ln << " " << sum << "\n";
    out.close();
    std::remove(f.c_str());
    return std::rename(tmp.c_str(), f.c_str()) == 0;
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
    int best = segFind(*this, id);
    return best < 0 ? head : seg[best];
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
    if (b.id <= 0) return -1;
    int t = take();
    if (t == NIL) return -2;
    pool[t].b = b;
    bool indexed = (order == 0 && !desc && idxOk && segN > 0);
    int prev = NIL, p;
    int* link;
    if (indexed) {
        int best = segFind(*this, b.id);
        prev = segPrev(*this, best);
        if (prev == NIL) { p = head; link = &head; }
        else { p = seg[best]; link = &pool[prev].next; }
    } else { p = head; link = &head; }
    while (p != NIL) {
        if (pool[p].b.id == b.id) { give(t); return -1; }
        if (indexed && pool[p].b.id > b.id) break;
        int c = cmp(b, pool[p].b, order);
        // 閾句笂杩欎釜鑺傜偣璇ユ帓鍦?b 鍓嶉潰鎵嶇户缁線鍚庢壘
        bool go = desc ? c < 0 : c > 0;
        if (!go) break;
        prev = p;
        link = &pool[p].next;
        p = pool[p].next;
    }
    // 鍏堣繛鍚庢柇
    pool[t].next = *link;
    *link = t;
    ++n;
    if (order == 0 && !desc) {
        if (idxOk) segInsert(*this, t);
        else rebuildIdx();
    }
    return t;
}

int Store::del(int id) {
    int prev = NIL;
    int p = findPrevIdx(*this, id, prev);
    if (p == NIL) return 0;
    if (pool[p].b.state == 1) return -1;    // 鍊熷嚭鍘荤殑涓嶈兘鍒?    int nx = pool[p].next;
    if (prev == NIL) head = nx;
    else pool[prev].next = nx;
    give(p);
    --n;
    if (idxOk) segErase(*this, p, nx);
    return 1;
}

bool Store::edit(int id, const Book& b) {
    int p = find(id);
    if (p == NIL) return false;
    if (b.id != id && find(b.id) != NIL) return false;
    Book old = pool[p].b;
    pool[p].b = b;
    bool moved = (old.id != b.id) ||
                 (order == 1 && old.cnt != b.cnt) ||
                 (order == 2 && old.date != b.date);
    if (moved) {
        moveNode(*this, p, order, desc);
        if (order == 0 && idxOk) rebuildIdx();
    }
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
    if (hasOverdue(sid, date)) return -5;   // 鏈夐€炬湡鏈繕锛屽厛杩樻竻鎵嶈兘鍐嶅€?    int p = find(bid);
    if (p == NIL) return -1;
    if (pool[p].b.state != 0) return -2;
    int* link = &lhead;
    while (*link != NIL && loans[*link].sid <= sid) {
        int q = *link;
        if (loans[q].sid == sid && loans[q].bid == bid && loans[q].back == 0) return -3;
        link = &loans[*link].next;
    }
    int t = ltake();
    if (t == NIL) return -4;
    loans[t].sid = sid;
    loans[t].bid = bid;
    loans[t].out = date;
    loans[t].back = 0;
    loans[t].next = *link;
    *link = t;
    ++ln;
    pool[p].b.state = 1;
    ++pool[p].b.cnt;
    if (order == 1) moveNode(*this, p, 1, desc);
    return t;
}

int Store::giveBack(int sid, int bid, int date) {
    int q = lhead;
    while (q != NIL && loans[q].sid <= sid) {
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

// 鍗曟潯鏈繕璁板綍瓒呰繃鍊熸湡鐨勫ぉ鏁帮紝0 琛ㄧず娌￠€炬湡鎴栧凡褰掕繕
int Store::overdueDays(int q, int today) {
    if (q < 0 || q >= MAXLOAN || loans[q].back != 0) return 0;
    int a = dateDays(loans[q].out), b = dateDays(today);
    if (a <= 0 || b <= 0) return 0;
    int d = b - a - loanDays;
    return d > 0 ? d : 0;
}

// 鍊熼摼鎸夊鍙峰崌搴忥紝鎵惧埌璇ュ鍙峰氨鑳芥彁鍓嶅仠
bool Store::hasOverdue(int sid, int today) {
    int q = lhead;
    while (q != NIL && loans[q].sid <= sid) {
        if (loans[q].sid == sid && overdueDays(q, today) > 0) return true;
        q = loans[q].next;
    }
    return false;
}

int Store::overdueList(int outQ[], int cap, int today) {
    int k = 0, q = lhead;
    while (q != NIL && k < cap) {
        if (overdueDays(q, today) > 0) outQ[k++] = q;
        q = loans[q].next;
    }
    return k;
}

// 鏈€杩?cap 涓湀鍊熷嚭閲忥紝ym[] 浠庤繎鍒拌繙锛寁al[] 瀵瑰簲鏉℃暟
int Store::monthWindow(int ym[], int val[], int cap, int today) {
    int k = 0, y = today / 10000, m = (today / 100) % 100;
    if (y < 1900 || m < 1 || m > 12 || cap <= 0) return 0;
    for (int i = 0; i < cap; ++i) {
        int mm = m - i, yy = y;
        while (mm <= 0) { mm += 12; --yy; }
        ym[i] = yy * 100 + mm;
        val[i] = 0;
        ++k;
    }
    int q = lhead;
    while (q != NIL) {
        int key = loans[q].out / 100;
        for (int i = 0; i < k; ++i)
            if (ym[i] == key) { ++val[i]; break; }
        q = loans[q].next;
    }
    return k;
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
    if (idxOk) {
        if (n == 0 && segN != 0) return false;
        if (n > 0 && (segN == 0 || seg[0] != head)) return false;
        int lastId = -1;
        for (int i = 0; i < segN; ++i) {
            if (seg[i] < 0 || seg[i] >= MAXN || !seen[seg[i]]) return false;
            int id = pool[seg[i]].b.id;
            if (id <= lastId) return false;
            lastId = id;
        }
    }
    return true;
}

    }
    return true;
}
