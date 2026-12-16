#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/uuid.hpp"

namespace ultrasimple::core {

struct ReferenceParse;

// A path such as "C1.height", "@<uuid>.width" or "leg.@<uuid>", held as
// separate segments. A segment is either a name (text typed by a user) or an
// identity (an entity id, written "@<32 hex digits>"). What a segment means
// depends on the scope it is resolved in: the head is resolved in the model
// that holds the expression, and each later segment in the scope the previous
// one names (a shape, and in future a submodel).
class Reference {
public:
    struct Segment {
        enum class Kind { Name, Identity };

        Kind kind = Kind::Name;
        std::string name;  // the text of a name; empty for an identity
        Uuid id;           // the entity id of an identity; nil for a name

        [[nodiscard]] static Segment make_name(std::string text);
        [[nodiscard]] static Segment make_identity(Uuid id);

        [[nodiscard]] bool is_identity() const noexcept { return kind == Kind::Identity; }

        // The name, or "@" followed by the id.
        [[nodiscard]] std::string to_string() const;

        [[nodiscard]] bool operator==(const Segment& other) const noexcept {
            return kind == other.kind && name == other.name && id == other.id;
        }
        [[nodiscard]] bool operator!=(const Segment& other) const noexcept {
            return !(*this == other);
        }
    };

    Reference() = default;

    // Fails for empty input, an empty segment (".a", "a.", "a..b") and a
    // segment that starts with '@' but is not followed by a valid id.
    [[nodiscard]] static ReferenceParse parse(std::string_view text);

    [[nodiscard]] bool empty() const noexcept { return segments_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return segments_.size(); }
    [[nodiscard]] bool is_nested() const noexcept { return segments_.size() > 1; }
    [[nodiscard]] const std::vector<Segment>& segments() const noexcept { return segments_; }

    // The first segment; the reference must not be empty.
    [[nodiscard]] const Segment& head() const { return segments_.front(); }

    // Everything after the head; empty when there is no tail.
    [[nodiscard]] Reference tail() const;

    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] bool operator==(const Reference& other) const noexcept {
        return segments_ == other.segments_;
    }
    [[nodiscard]] bool operator!=(const Reference& other) const noexcept {
        return !(*this == other);
    }

private:
    std::vector<Segment> segments_;
};

// The result of Reference::parse: a reference, or the reason there is none.
struct ReferenceParse {
    std::optional<Reference> reference;
    std::string error;
};

}  // namespace ultrasimple::core
