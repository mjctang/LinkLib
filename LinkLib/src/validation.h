#pragma once

#include "store.h"
#include <string>

namespace validation {

// 最多九位，逐位累加不会超出 int 的范围。
// 只有整段输入合法才给 out 赋值，避免把 123abc 当成 123。
inline bool parseDigits(const std::string& text, int& out) {
    if (text.empty() || text.size() > 9) return false;
    int value = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') return false;
        value = value * 10 + (ch - '0');
    }
    out = value;
    return true;
}

// 学号和书号都要求正整数。前导零计入长度，转成整数后不保留。
inline bool parseId(const std::string& text, int& out) {
    int id;
    if (!parseDigits(text, id) || id == 0) return false;
    out = id;
    return true;
}

// 日期沿用表单的年份范围，复用 dateDays 判断月末和闰日。
inline bool parseDate(const std::string& text, int& out) {
    int date;
    if (text.size() != 8 || !parseDigits(text, date)) return false;
    if (date < 20000101 || date > 21001231 || dateDays(date) == 0) return false;
    out = date;
    return true;
}

}  // namespace validation
