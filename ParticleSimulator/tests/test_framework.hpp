#pragma once

// A tiny zero-dependency test framework. Tests self-register via the TEST()
// macro; test_main.cpp calls tf::run_all(). Keeping it in-tree avoids pulling a
// full framework into the build while the project is still small.

#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace tf {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

inline int& failure_count() {
    static int f = 0;
    return f;
}

struct Registrar {
    Registrar(const std::string& n, std::function<void()> fn) {
        registry().push_back({n, std::move(fn)});
    }
};

inline void report_failure(const char* file, int line, const std::string& msg) {
    ++failure_count();
    std::cerr << "    FAIL " << file << ":" << line << "  " << msg << "\n";
}

inline int run_all() {
    int failedTests = 0;
    for (auto& t : registry()) {
        const int before = failure_count();
        try {
            t.fn();
        } catch (const std::exception& e) {
            report_failure("<exception>", 0, std::string("threw: ") + e.what());
        } catch (...) {
            report_failure("<exception>", 0, "threw unknown exception");
        }
        if (failure_count() == before) {
            std::cout << "[  OK  ] " << t.name << "\n";
        } else {
            std::cout << "[ FAIL ] " << t.name << "\n";
            ++failedTests;
        }
    }
    const int total = static_cast<int>(registry().size());
    std::cout << "\n" << (total - failedTests) << "/" << total << " tests passed\n";
    return failedTests == 0 ? 0 : 1;
}

} // namespace tf

#define TEST(name)                                                       \
    static void name();                                                  \
    static ::tf::Registrar registrar_##name(#name, name);                \
    static void name()

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond))                                                     \
            ::tf::report_failure(__FILE__, __LINE__,                     \
                                 "CHECK failed: " #cond);                \
    } while (0)

#define CHECK_MSG(cond, msg)                                             \
    do {                                                                 \
        if (!(cond))                                                     \
            ::tf::report_failure(__FILE__, __LINE__,                     \
                                 std::string("CHECK failed: " #cond " | ") + (msg)); \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                            \
    do {                                                                 \
        const double _a = (a), _b = (b);                                 \
        if (std::fabs(_a - _b) > (eps))                                  \
            ::tf::report_failure(__FILE__, __LINE__,                     \
                                 "CHECK_NEAR failed: " #a " vs " #b);    \
    } while (0)
