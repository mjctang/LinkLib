#include "validation.h"
#include <cassert>
#include <cstdio>

#ifdef NDEBUG
#error Compile these tests without -DNDEBUG.
#endif

int main() {
    using namespace validation;
    int sid = 0;
    assert(parseId("20260001", sid) && sid == 20260001);
    assert(parseId("000000001", sid) && sid == 1);
    assert(parseId("999999999", sid) && sid == 999999999);
    // 校验失败后，保留上一次合法值。
    for (const char* s : {"", "0", "000", "-1", "+1", "1.5", "12a", " 7", "7 ", "１２",
                          "0000000001", "1000000000"})
        assert(!parseId(s, sid) && sid == 999999999);
    assert(!parseId(std::string(200, '9'), sid));
    assert(!parseId(std::string("1\0x", 3), sid));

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
