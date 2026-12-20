#include "core/reference.hpp"

#include <utility>

namespace ultrasimple::core {

Reference::Segment Reference::Segment::make_name(std::string text) {
    Segment segment;
    segment.kind = Kind::Name;
    segment.name = std::move(text);
    return segment;
}

Reference::Segment Reference::Segment::make_identity(Uuid id) {
    Segment segment;
    segment.kind = Kind::Identity;
    segment.id = std::move(id);
    return segment;
}

std::string Reference::Segment::to_string() const {
    return is_identity() ? "@" + id.str() : name;
}

ReferenceParse Reference::parse(std::string_view text) {
    const auto malformed = [&text]() {
        return ReferenceParse{std::nullopt, "malformed reference '" + std::string(text) + "'"};
    };
    if (text.empty()) {
        return malformed();
    }

    Reference result;
    std::size_t start = 0;
    for (;;) {
        const std::size_t separator = text.find('.', start);
        const std::size_t end = separator == std::string_view::npos ? text.size() : separator;
        if (end == start) {
            return malformed();
        }

        const std::string_view piece = text.substr(start, end - start);
        if (piece.front() == '@') {
            Uuid id;
            if (!Uuid::parse(piece.substr(1), id)) {
                return ReferenceParse{
                    std::nullopt, "malformed UUID reference '" + std::string(piece) + "'"};
            }
            result.segments_.push_back(Segment::make_identity(std::move(id)));
        } else {
            result.segments_.push_back(Segment::make_name(std::string(piece)));
        }

        if (separator == std::string_view::npos) {
            return ReferenceParse{std::move(result), {}};
        }
        start = separator + 1;
    }
}

Reference Reference::from_segments(std::vector<Segment> segments) {
    Reference result;
    result.segments_ = std::move(segments);
    return result;
}

Reference Reference::tail() const { return drop_front(1); }

Reference Reference::drop_front(std::size_t count) const {
    Reference result;
    if (segments_.size() > count) {
        result.segments_.assign(segments_.begin() + static_cast<std::ptrdiff_t>(count),
                                segments_.end());
    }
    return result;
}

Reference Reference::with_head(Segment head) const {
    Reference result;
    result.segments_.push_back(std::move(head));
    if (segments_.size() > 1) {
        result.segments_.insert(result.segments_.end(), segments_.begin() + 1, segments_.end());
    }
    return result;
}

std::string Reference::to_string() const {
    std::string text;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (i != 0) {
            text.push_back('.');
        }
        text += segments_[i].to_string();
    }
    return text;
}

}  // namespace ultrasimple::core
