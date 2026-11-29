#pragma once

#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace test {

struct Case {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failure_count() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(std::string name, std::function<void()> fn) {
        registry().push_back({std::move(name), std::move(fn)});
    }
};

inline void report_failure(const char* file, int line, const std::string& message) {
    ++failure_count();
    std::cerr << file << ':' << line << ": " << message << '\n';
}

inline int run_all() {
    for (auto& test_case : registry()) {
        const int before = failure_count();
        try {
            test_case.fn();
        } catch (const std::exception& error) {
            report_failure(__FILE__, __LINE__,
                           test_case.name + " threw: " + std::string(error.what()));
        }
        if (failure_count() == before) {
            std::cout << "[pass] " << test_case.name << '\n';
        } else {
            std::cout << "[fail] " << test_case.name << '\n';
        }
    }
    if (failure_count() != 0) {
        std::cerr << failure_count() << " failure(s)\n";
        return 1;
    }
    std::cout << registry().size() << " test(s) passed\n";
    return 0;
}

}  // namespace test

#define TEST(name)                                             \
    static void name();                                        \
    static test::Registrar registrar_##name(#name, name);      \
    static void name()

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            test::report_failure(__FILE__, __LINE__, "CHECK failed: " #condition); \
        }                                                                      \
    } while (false)

#define CHECK_NEAR(actual, expected, tolerance)                                      \
    do {                                                                             \
        const double a_ = (actual);                                                  \
        const double e_ = (expected);                                                \
        if (std::abs(a_ - e_) > (tolerance)) {                                       \
            test::report_failure(__FILE__, __LINE__,                                 \
                                 "CHECK_NEAR failed: " #actual " = " +               \
                                     std::to_string(a_) + ", expected " +            \
                                     std::to_string(e_));                            \
        }                                                                            \
    } while (false)

#define CHECK_THROWS_KIND(expression, expected_kind)                                  \
    do {                                                                              \
        bool caught_ = false;                                                         \
        try {                                                                         \
            (void)(expression);                                                       \
        } catch (const ultrasimple::expr::Error& error) {                             \
            caught_ = true;                                                           \
            if (error.kind() != (expected_kind)) {                                    \
                test::report_failure(__FILE__, __LINE__,                              \
                                     "wrong error kind for " #expression);            \
            }                                                                         \
        }                                                                             \
        if (!caught_) {                                                               \
            test::report_failure(__FILE__, __LINE__,                                  \
                                 "expected exception from " #expression);             \
        }                                                                             \
    } while (false)
