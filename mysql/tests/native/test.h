// Minimal self-contained test harness (no third-party framework).
#ifndef FDM_TEST_H
#define FDM_TEST_H

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fdmtest {

struct Case {
    const char* name;
    std::function<void()> fn;
    bool live;
};

std::vector<Case>& registry();
void fail(const char* file, int line, const std::string& message);

struct Registrar {
    Registrar(const char* name, std::function<void()> fn, bool live) { registry().push_back({name, std::move(fn), live}); }
};

template <typename A, typename B>
void check_eq(const A& a, const B& b, const char* ea, const char* eb, const char* file, int line) {
    if (!(a == b)) {
        std::ostringstream os;
        os << "CHECK_EQ(" << ea << ", " << eb << ") failed: [" << a << "] vs [" << b << "]";
        fail(file, line, os.str());
    }
}

}  // namespace fdmtest

#define FDM_CAT2(a, b) a##b
#define FDM_CAT(a, b) FDM_CAT2(a, b)
#define TEST_CASE(name)                                                                       \
    static void FDM_CAT(test_fn_, __LINE__)();                                                \
    static fdmtest::Registrar FDM_CAT(test_reg_, __LINE__)(name, FDM_CAT(test_fn_, __LINE__), false); \
    static void FDM_CAT(test_fn_, __LINE__)()
#define LIVE_TEST_CASE(name)                                                                  \
    static void FDM_CAT(test_fn_, __LINE__)();                                                \
    static fdmtest::Registrar FDM_CAT(test_reg_, __LINE__)(name, FDM_CAT(test_fn_, __LINE__), true); \
    static void FDM_CAT(test_fn_, __LINE__)()
#define CHECK(cond) \
    do { if (!(cond)) fdmtest::fail(__FILE__, __LINE__, "CHECK(" #cond ") failed"); } while (0)
#define CHECK_EQ(a, b) fdmtest::check_eq((a), (b), #a, #b, __FILE__, __LINE__)

#endif
