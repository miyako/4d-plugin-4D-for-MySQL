#include <cstdlib>
#include <cstring>

#include "test.h"

namespace fdmtest {

std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

static int g_failures = 0;
static const char* g_current = "";

void fail(const char* file, int line, const std::string& message) {
    ++g_failures;
    std::cerr << "  FAIL [" << g_current << "] " << file << ":" << line << ": " << message << "\n";
}

}  // namespace fdmtest

// Live tests run only when FDM_TEST_SERVER is set, e.g.
//   FDM_TEST_SERVER=127.0.0.1 FDM_TEST_USER=fourd FDM_TEST_PASSWORD=... FDM_TEST_DATABASE=fourd_test
int main(int argc, char** argv) {
    const bool live = std::getenv("FDM_TEST_SERVER") != nullptr;
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0, skipped = 0;
    for (auto& c : fdmtest::registry()) {
        if (filter && !std::strstr(c.name, filter)) continue;
        if (c.live && !live) {
            ++skipped;
            continue;
        }
        fdmtest::g_current = c.name;
        int before = fdmtest::g_failures;
        try {
            c.fn();
        } catch (const std::exception& e) {
            fdmtest::fail(__FILE__, __LINE__, std::string("exception: ") + e.what());
        }
        std::cout << (fdmtest::g_failures == before ? "ok   " : "FAIL ") << c.name << "\n";
        ++run;
    }
    std::cout << run << " tests run, " << skipped << " live tests skipped, " << fdmtest::g_failures
              << " failures\n";
    return fdmtest::g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
