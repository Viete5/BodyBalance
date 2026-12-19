#ifndef TEST_RESULTS_HPP
#define TEST_RESULTS_HPP

#include <expected>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace test {

template<typename T>
T must(std::expected<T, std::string> result, std::source_location where = std::source_location::current()) {
    if (!result) {
        throw std::runtime_error(std::string(where.file_name()) + ":" + std::to_string(where.line()) +
                                 ": " + result.error());
    }
    if constexpr (!std::is_void_v<T>) return std::move(*result);
}

template<typename T>
void expect_error(const std::expected<T, std::string>& result, std::string_view fragment, const char* message) {
    if (result) {
        throw std::runtime_error(std::string(message) + ": expected a failure");
    }
    if (!result.error().contains(fragment)) {
        throw std::runtime_error(std::string(message) + ": " + result.error());
    }
}

}  // namespace test

#endif // TEST_RESULTS_HPP
