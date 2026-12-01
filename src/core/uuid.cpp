#include "core/uuid.hpp"

#include <array>
#include <cstdint>
#include <random>

namespace ultrasimple::core {
namespace {

bool is_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

std::mt19937_64& engine() {
    static std::mt19937_64 generator{std::random_device{}()};
    return generator;
}

}  // namespace

Uuid Uuid::generate() {
    std::array<std::uint8_t, 16> bytes{};
    std::uniform_int_distribution<int> distribution(0, 255);
    for (auto& byte : bytes) {
        byte = static_cast<std::uint8_t>(distribution(engine()));
    }

    bytes[6] = static_cast<std::uint8_t>((bytes[6] & 0x0F) | 0x40);
    bytes[8] = static_cast<std::uint8_t>((bytes[8] & 0x3F) | 0x80);

    static constexpr char kHex[] = "0123456789abcdef";
    std::string text;
    text.reserve(32);
    for (const auto byte : bytes) {
        text.push_back(kHex[byte >> 4]);
        text.push_back(kHex[byte & 0x0F]);
    }
    return Uuid(std::move(text));
}

bool Uuid::parse(std::string_view text, Uuid& out) noexcept {
    if (!is_valid(text)) {
        return false;
    }
    std::string normalized(text);
    for (auto& c : normalized) {
        if (c >= 'A' && c <= 'F') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    out = Uuid(std::move(normalized));
    return true;
}

bool Uuid::is_valid(std::string_view text) noexcept {
    if (text.size() != kLength) {
        return false;
    }
    for (const char c : text) {
        if (!is_hex(c)) {
            return false;
        }
    }
    return true;
}

}  // namespace ultrasimple::core
