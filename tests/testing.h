#pragma once

// Minimal test harness: no third-party test framework is used in this project.

#include "cams/bytes.h"
#include "cams/random.h"

#include <exception>
#include <filesystem>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace cams_test {

struct Failure {
    std::string message;
};

template <class T>
std::string show(const T& value)
{
    if constexpr (std::is_same_v<T, cams::Bytes>) {
        return "[" + cams::toHex(value, " ") + "]";
    } else if constexpr (std::is_convertible_v<const T&, std::string_view>) {
        return "\"" + std::string(std::string_view(value)) + "\"";
    } else if constexpr (std::is_enum_v<T>) {
        return std::to_string(static_cast<long long>(value));
    } else if constexpr (std::is_integral_v<T>) {
        return std::to_string(value);
    } else {
        return "<value>";
    }
}

template <class A, class B>
bool equal(const A& a, const B& b)
{
    if constexpr (std::is_integral_v<A> && std::is_integral_v<B> && !std::is_same_v<A, bool> &&
                  !std::is_same_v<B, bool>) {
        return std::cmp_equal(a, b);
    } else {
        return a == b;
    }
}

template <class A, class B>
void checkEqual(const A& a, const B& b, const char* textA, const char* textB, const char* file, int line)
{
    if (!equal(a, b)) {
        std::ostringstream out;
        out << file << ":" << line << ": CHECK_EQ(" << textA << ", " << textB << ") failed: " << show(a)
            << " != " << show(b);
        throw Failure{out.str()};
    }
}

inline std::string where(const char* file, int line)
{
    return std::string(file) + ":" + std::to_string(line) + ": ";
}

// A fresh directory under %TEMP%, removed with its contents on destruction.
class TempDir {
public:
    TempDir()
        : path_(std::filesystem::temp_directory_path() / ("cams-test-" + cams::toHex(cams::randomBytes(8))))
    {
        std::filesystem::create_directories(path_);
    }
    ~TempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

class Runner {
public:
    void add(std::string name, std::function<void()> test) { tests_.push_back({std::move(name), std::move(test)}); }

    int run()
    {
        int failed = 0;
        for (const auto& [name, test] : tests_) {
            try {
                test();
                std::cout << "[ PASS ] " << name << "\n";
            } catch (const Failure& f) {
                ++failed;
                std::cout << "[ FAIL ] " << name << "\n         " << f.message << "\n";
            } catch (const std::exception& e) {
                ++failed;
                std::cout << "[ FAIL ] " << name << "\n         unexpected exception: " << e.what() << "\n";
            }
        }
        std::cout << "\n" << tests_.size() - static_cast<std::size_t>(failed) << " passed, " << failed
                  << " failed\n";
        return failed == 0 ? 0 : 1;
    }

private:
    std::vector<std::pair<std::string, std::function<void()>>> tests_;
};

} // namespace cams_test

#define CHECK(cond)                                                                                     \
    do {                                                                                                \
        if (!(cond)) throw ::cams_test::Failure{::cams_test::where(__FILE__, __LINE__) + "CHECK(" #cond ") failed"}; \
    } while (0)

#define CHECK_EQ(a, b) ::cams_test::checkEqual((a), (b), #a, #b, __FILE__, __LINE__)

#define CHECK_THROWS(expr, Type)                                                                        \
    do {                                                                                                \
        bool thrown_ = false;                                                                           \
        try {                                                                                           \
            (void)(expr);                                                                               \
        } catch (const Type&) {                                                                         \
            thrown_ = true;                                                                             \
        }                                                                                               \
        if (!thrown_) {                                                                                 \
            throw ::cams_test::Failure{::cams_test::where(__FILE__, __LINE__) + #expr " did not throw " #Type}; \
        }                                                                                               \
    } while (0)
