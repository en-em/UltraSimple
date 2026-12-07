#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ultrasimple::core {

// A dotted reference such as "C1.height", held as separate components so that
// the head can be resolved first and the remainder handed to the entity it
// names (a shape today, a submodel later).
class QualifiedName {
public:
    QualifiedName() = default;

    // Returns nullopt for empty input or an empty component (".a", "a.", "a..b").
    static std::optional<QualifiedName> parse(std::string_view text);

    [[nodiscard]] bool empty() const noexcept { return components_.empty(); }
    [[nodiscard]] bool is_qualified() const noexcept { return components_.size() > 1; }
    [[nodiscard]] const std::vector<std::string>& components() const noexcept {
        return components_;
    }
    [[nodiscard]] std::string_view head() const noexcept {
        return components_.empty() ? std::string_view{} : std::string_view{components_.front()};
    }

    // Everything after the head; empty when there is no tail.
    [[nodiscard]] QualifiedName tail() const;

    [[nodiscard]] std::string to_string() const;

private:
    std::vector<std::string> components_;
};

}  // namespace ultrasimple::core
