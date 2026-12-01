#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace ultrasimple::core {

class Uuid {
public:
    static constexpr std::size_t kLength = 32;

    Uuid() = default;

    static Uuid generate();

    static bool parse(std::string_view text, Uuid& out) noexcept;

    static bool is_valid(std::string_view text) noexcept;

    [[nodiscard]] const std::string& str() const noexcept { return value_; }

    [[nodiscard]] bool is_nil() const noexcept { return value_.empty(); }

    [[nodiscard]] bool operator==(const Uuid& other) const noexcept {
        return value_ == other.value_;
    }

    [[nodiscard]] bool operator!=(const Uuid& other) const noexcept {
        return value_ != other.value_;
    }

    [[nodiscard]] bool operator<(const Uuid& other) const noexcept {
        return value_ < other.value_;
    }

private:
    explicit Uuid(std::string value) : value_(std::move(value)) {}

    std::string value_;
};

struct UuidHash {
    std::size_t operator()(const Uuid& uuid) const noexcept {
        return std::hash<std::string>{}(uuid.str());
    }
};

}  // namespace ultrasimple::core
