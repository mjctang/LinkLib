#include "validation.h"
#include <cassert>
#include <cstdio>
#include <string>

#ifdef NDEBUG
#error Compile these tests without -DNDEBUG.
#endif

static void testIdLengths() {
    // 学号和书号共用 parseId。每个合法长度都检查上下边界。
    for (int length = 1; length <= 9; ++length) {
        int id = 0;
        std::string padded = std::string(length - 1, '0') + "1";
        assert(validation::parseId(padded, id) && id == 1);
        assert(!validation::parseId(std::string(length, '0'), id) && id == 1);
        std::string largest(length, '9');
        assert(validation::parseId(largest, id) && std::to_string(id) == largest);
    }
}

static void testCalendar() {
    // 在 2000～2100 年内，2000 是闰年，2100 是唯一不能按四年一闰处理的年份。
    const int monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int accepted = 0, rejected = 0;
    for (int year = 2000; year <= 2100; ++year) {
        const bool leap = year % 4 == 0 && year != 2100;
        for (int month = 1; month <= 12; ++month) {
            int last = monthDays[month - 1] + (month == 2 && leap ? 1 : 0);
            for (int day = 1; day <= 31; ++day) {
                const int input = year * 10000 + month * 100 + day;
                int date = -1;
                const bool ok = validation::parseDate(std::to_string(input), date);
                if (day <= last) {
                    assert(ok && date == input);
                    ++accepted;
                } else {
                    assert(!ok && date == -1);
                    ++rejected;
                }
            }
        }
    }
    std::printf("Calendar: %d valid dates, %d invalid dates.\n", accepted, rejected);
}

int main() {
    using namespace validation;
    testIdLengths();
    testCalendar();
    int sid = 0;
    assert(parseId("20260001", sid) && sid == 20260001);
    assert(parseId("000000001", sid) && sid == 1);
    assert(parseId("999999999", sid) && sid == 999999999);
    // 校验失败后，保留上一次合法值。
    for (const char* s : {"", "0", "000", "-1", "+1", "1.5", "12a", " 7", "7 ", "１２",
                          "0000000001", "1000000000"})
        assert(!parseId(s, sid) && sid == 999999999);
    assert(!parseId(std::string(200, '9'), sid) && sid == 999999999);
    assert(!parseId(std::string("1\0x", 3), sid) && sid == 999999999);

    int date = 0;
    assert(parseDate("20000101", date) && date == 20000101);
    assert(parseDate("20000229", date) && date == 20000229);
    assert(parseDate("20240229", date) && date == 20240229);
    assert(parseDate("20240430", date) && date == 20240430);
    assert(parseDate("21001231", date) && date == 21001231);
    for (const char* s : {"", "19991231", "21010101", "21000229", "20230229", "20240431",
                          "20240001", "20241301", "20240100", "20240132", "202421",
                          "2024-02-29", "2024022a", "020240229"})
        assert(!parseDate(s, date) && date == 21001231);
    std::puts("Validation tests passed.");
}
