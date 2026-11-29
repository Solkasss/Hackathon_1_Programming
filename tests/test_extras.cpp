// Tests of the extra modules (ideas from the document "Queue Desk: analogues research and ideas
// for development") and of the input helpers. Build and run (or use CMake + ctest):
//   g++ -std=c++17 -Wall -Wextra -fsanitize=address -Isrc -o extras_run tests/test_extras.cpp $(ls src/*.cpp | grep -v main.cpp)
//   ./extras_run

#include <climits>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>

#include "CallForecast.h"
#include "FindById.h"
#include "Input.h"
#include "Messages.h"
#include "Operations.h"
#include "TypeStats.h"
#include "WaitTime.h"

static int g_passed = 0, g_failed = 0;
static const char* g_test = "";

#define CHECK(cond) do { \
    if (cond) ++g_passed; \
    else { ++g_failed; std::cout << "FAIL [" << g_test << "] " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; } \
} while (0)

#define RUN(fn) do { g_test = #fn; fn(); } while (0)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

static void reg(DeskState& d, const char* name, VisitorType t) {
    Visitor v;
    CHECK(registerVisitor(d, name, t, v) == Result::OK);
}

static void registerSeven(DeskState& d) {
    reg(d, "Ivan",   VisitorType::REGULAR);   // 1
    reg(d, "Olena",  VisitorType::PRIORITY);  // 2
    reg(d, "Petro",  VisitorType::REGULAR);   // 3
    reg(d, "Maria",  VisitorType::PRIORITY);  // 4
    reg(d, "Oksana", VisitorType::PRIORITY);  // 5
    reg(d, "Taras",  VisitorType::PRIORITY);  // 6
    reg(d, "Anna",   VisitorType::REGULAR);   // 7
}

static void call(DeskState& d) {
    Visitor v;
    CHECK(callNext(d, v) == Result::OK);
}

static void rec(DeskState& d, int m) { CHECK(recordDuration(d, m) == Result::OK); }

static std::string forecast(const DeskState& d, int limit, int* count = nullptr) {
    std::ostringstream out;
    int n = forecastCalls(d, limit, out);
    if (count) *count = n;
    return out.str();
}

// ============================================================================
// Input
// ============================================================================

static void test_parse_int_ok() {
    int v = 0;
    CHECK(parseInt("5", v) && v == 5);
    CHECK(parseInt("  240  ", v) && v == 240);
    CHECK(parseInt("-1", v) && v == -1);
    CHECK(parseInt("+7", v) && v == 7);
    CHECK(parseInt("0", v) && v == 0);
    CHECK(parseInt("007", v) && v == 7);
    CHECK(parseInt("2147483647", v) && v == INT_MAX);
    CHECK(parseInt("-2147483648", v) && v == INT_MIN);
    CHECK(parseInt("10\r", v) && v == 10);
}

static void test_parse_int_rejects() {
    int v = 42;
    CHECK(!parseInt("", v));
    CHECK(!parseInt("   ", v));
    CHECK(!parseInt("abc", v));
    CHECK(!parseInt("5.5", v));                          // fractional
    CHECK(!parseInt("5,5", v));
    CHECK(!parseInt("12abc", v));                        // stoi would accept it as 12
    CHECK(!parseInt("1 2", v));
    CHECK(!parseInt("-", v));
    CHECK(!parseInt("+", v));
    CHECK(!parseInt("--1", v));
    CHECK(!parseInt("2147483648", v));                   // overflow
    CHECK(!parseInt("-2147483649", v));
    CHECK(!parseInt("99999999999999999999999", v));
    CHECK(v == 42);                                      // out is unchanged on failure
}

static void test_trim_and_digits() {
    CHECK(trimSpaces("  Ivan \t") == "Ivan");
    CHECK(trimSpaces("") == "");
    CHECK(trimSpaces("   ") == "");
    CHECK(isAllDigits("123"));
    CHECK(!isAllDigits(""));
    CHECK(!isAllDigits("12a"));
    CHECK(!isAllDigits("-1"));
}

static void test_read_line() {
    std::istringstream in("first\r\nsecond\n");
    std::string s;
    CHECK(readLine(in, s) && s == "first");              // '\r' removed
    CHECK(readLine(in, s) && s == "second");
    CHECK(!readLine(in, s));                             // EOF
}

static void test_messages_not_empty() {
    const Result all[] = {Result::OK, Result::QueuesEmpty, Result::NoCurrent, Result::NotWaiting,
                          Result::NameEmpty, Result::NameTooLong, Result::NameBadChars,
                          Result::DurationOutOfRange, Result::NothingToReturn, Result::NoDurationData};
    for (Result r : all) CHECK(std::string(resultMessage(r)).size() > 0);
}

// ============================================================================
// X2: forecast of the call order
// ============================================================================

static void test_forecast_table7() {
    DeskState d;
    registerSeven(d);
    int n = 0;
    CHECK(forecast(d, 100, &n) == "2, 4, 5, 1, 6, 3, 7");   // matches table 7
    CHECK(n == 7);
    destroyDesk(d);
}

static void test_forecast_matches_real_calls() {
    DeskState d;
    for (int i = 1; i <= 60; ++i) reg(d, "Vi", (i % 4 == 0) ? VisitorType::REGULAR : VisitorType::PRIORITY);
    call(d); call(d);                                    // counter is non-zero
    std::string predicted = forecast(d, 1000);

    std::ostringstream actual;
    Visitor v;
    bool first = true;
    while (callNext(d, v) == Result::OK) {
        if (!first) actual << ", ";
        actual << v.id;
        first = false;
    }
    CHECK(predicted == actual.str());                    // forecast == actual calls
    destroyDesk(d);
}

static void test_forecast_limit_and_empty() {
    DeskState d;
    int n = -1;
    CHECK(forecast(d, 10, &n) == "" && n == 0);          // empty queues
    registerSeven(d);
    CHECK(forecast(d, 3, &n) == "2, 4, 5" && n == 3);
    CHECK(forecast(d, 0, &n) == "" && n == 0);
    destroyDesk(d);
}

static void test_forecast_is_readonly() {
    DeskState d;
    registerSeven(d);
    call(d);
    int streak = d.priorityStreak, pr = d.priority.size, rg = d.regular.size;
    forecast(d, 100);
    CHECK(d.priorityStreak == streak && d.priority.size == pr && d.regular.size == rg);
    CHECK(d.hasCurrent && d.current.id == 2);
    destroyDesk(d);
}

static void test_forecast_after_cancel() {
    DeskState d;
    registerSeven(d);
    CHECK(cancelTicket(d, 5) == Result::OK);
    CHECK(forecast(d, 100) == "2, 4, 6, 1, 3, 7");       // row of table 7
    destroyDesk(d);
}

// ============================================================================
// X1: estimated waiting time
// ============================================================================

static void test_wait_no_data() {
    DeskState d;
    registerSeven(d);
    int ahead = -1;
    double m = -1;
    CHECK(estimateWait(d, 1, ahead, m) == Result::NoDurationData);
    CHECK(ahead == 3);                                   // the number of people is known anyway
    destroyDesk(d);
}

static void test_wait_with_average() {
    DeskState d;
    registerSeven(d);
    call(d); rec(d, 5);                                  // 2
    call(d); rec(d, 10);                                 // 4   -> average 7.5
    int ahead = -1;
    double m = -1;
    // next: 5, 1 (counter 2 -> 3 after 5, then REGULAR 1)
    CHECK(estimateWait(d, 1, ahead, m) == Result::OK);
    CHECK(ahead == 1 && near(m, 7.5));
    CHECK(estimateWait(d, 5, ahead, m) == Result::OK);
    CHECK(ahead == 0 && near(m, 0.0));                   // next one
    destroyDesk(d);
}

static void test_wait_not_waiting() {
    DeskState d;
    registerSeven(d);
    call(d); rec(d, 5);
    int ahead = -7;
    double m = -7;
    CHECK(estimateWait(d, 2, ahead, m) == Result::NotWaiting);   // already served
    CHECK(estimateWait(d, 99, ahead, m) == Result::NotWaiting);
    CHECK(ahead == -7 && near(m, -7));                   // nothing was filled
    destroyDesk(d);
}

// ============================================================================
// X3: statistics per type
// ============================================================================

static void test_type_stats() {
    DeskState d;
    registerSeven(d);
    call(d); rec(d, 5);                                  // 2 PRIORITY
    call(d); rec(d, 10);                                 // 4 PRIORITY
    call(d); rec(d, 6);                                  // 5 PRIORITY
    call(d); rec(d, 4);                                  // 1 REGULAR
    call(d);                                             // 6 PRIORITY at the window
    call(d);                                             // 6 closed without duration, 3 at the window

    int served = -1;
    double avg = -1;
    CHECK(getTypeStats(d, VisitorType::PRIORITY, served, avg) == Result::OK);
    CHECK(served == 4 && near(avg, 7.0));                // 6 is in served, but not in the average
    CHECK(getTypeStats(d, VisitorType::REGULAR, served, avg) == Result::OK);
    CHECK(served == 1 && near(avg, 4.0));                // current visitor 3 is not counted

    int all = 0, waiting = 0;
    double total = 0;
    getStats(d, all, waiting, total);
    int p = 0, r = 0;
    double tmp = 0;
    getTypeStats(d, VisitorType::PRIORITY, p, tmp);
    getTypeStats(d, VisitorType::REGULAR, r, tmp);
    CHECK(p + r == all);                                 // sum over types == total
    destroyDesk(d);
}

static void test_type_stats_empty_and_return() {
    DeskState d;
    int served = -1;
    double avg = -1;
    CHECK(getTypeStats(d, VisitorType::REGULAR, served, avg) == Result::NoDurationData);
    CHECK(served == 0);

    reg(d, "Solo", VisitorType::REGULAR);
    call(d); rec(d, 8);
    CHECK(getTypeStats(d, VisitorType::REGULAR, served, avg) == Result::OK && served == 1);
    Visitor out;
    CHECK(returnLastServed(d, out) == Result::OK);
    CHECK(getTypeStats(d, VisitorType::REGULAR, served, avg) == Result::NoDurationData);
    CHECK(served == 0);                                  // return decreased the count
    destroyDesk(d);
}

// ============================================================================
// X4: search by ticket number
// ============================================================================

static int byId(const DeskState& d, int id, std::string* text = nullptr) {
    std::ostringstream out;
    int n = findVisitorById(d, id, out);
    if (text) *text = out.str();
    return n;
}

static void test_find_by_id_all_states() {
    DeskState d;
    registerSeven(d);
    call(d); rec(d, 5);                                  // 2 served
    call(d);                                             // 4 at the window
    std::string t;
    CHECK(byId(d, 2, &t) == 1 && t == "#2 Olena (PRIORITY) - served\n");
    CHECK(byId(d, 4, &t) == 1 && t == "#4 Maria (PRIORITY) - at the window\n");
    CHECK(byId(d, 7, &t) == 1 && t == "#7 Anna (REGULAR) - waiting\n");
    CHECK(byId(d, 5, &t) == 1 && t.find("waiting") != std::string::npos);
    destroyDesk(d);
}

static void test_find_by_id_missing() {
    DeskState d;
    registerSeven(d);
    CHECK(cancelTicket(d, 3) == Result::OK);
    std::string t;
    CHECK(byId(d, 3, &t) == 0 && t.find("No visitor") != std::string::npos);   // cancelled
    CHECK(byId(d, 0) == 0);
    CHECK(byId(d, -1) == 0);
    CHECK(byId(d, INT_MAX) == 0);
    DeskState empty;
    CHECK(byId(empty, 1) == 0);
    destroyDesk(d);
}

static void test_find_by_id_many() {
    DeskState d;
    for (int i = 0; i < 1000; ++i) reg(d, "Vi", (i % 2) ? VisitorType::REGULAR : VisitorType::PRIORITY);
    for (int i = 0; i < 400; ++i) call(d);
    CHECK(byId(d, 1) == 1);
    CHECK(byId(d, 1000) == 1);
    CHECK(byId(d, 1001) == 0);
    destroyDesk(d);
}

int main() {
    RUN(test_parse_int_ok);
    RUN(test_parse_int_rejects);
    RUN(test_trim_and_digits);
    RUN(test_read_line);
    RUN(test_messages_not_empty);

    RUN(test_forecast_table7);
    RUN(test_forecast_matches_real_calls);
    RUN(test_forecast_limit_and_empty);
    RUN(test_forecast_is_readonly);
    RUN(test_forecast_after_cancel);

    RUN(test_wait_no_data);
    RUN(test_wait_with_average);
    RUN(test_wait_not_waiting);

    RUN(test_type_stats);
    RUN(test_type_stats_empty_and_return);

    RUN(test_find_by_id_all_states);
    RUN(test_find_by_id_missing);
    RUN(test_find_by_id_many);

    std::cout << g_passed << " passed, " << g_failed << " failed\n";
    return g_failed ? 1 : 0;
}
