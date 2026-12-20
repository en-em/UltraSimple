#include <string>
#include <vector>

#include "core/reference.hpp"
#include "core/uuid.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Reference;
using ultrasimple::core::Uuid;

namespace {

Reference parsed(const std::string& text) {
    auto result = Reference::parse(text);
    CHECK(result.reference.has_value());
    return result.reference.value_or(Reference());
}

}  // namespace

TEST(from_segments_builds_the_same_reference_as_parse) {
    const Uuid a = Uuid::generate();
    const Reference built = Reference::from_segments(
        {Reference::Segment::make_identity(a), Reference::Segment::make_name("width")});
    CHECK(built == parsed("@" + a.str() + ".width"));
    CHECK(built.size() == 2);
    CHECK(built.to_string() == "@" + a.str() + ".width");
}

TEST(from_segments_of_nothing_is_empty) {
    CHECK(Reference::from_segments({}).empty());
}

TEST(last_is_the_final_segment) {
    CHECK(parsed("w").last().name == "w");
    CHECK(parsed("leg.foot.width").last().name == "width");
    const Uuid a = Uuid::generate();
    const Reference reference = parsed("leg.@" + a.str());
    CHECK(reference.last().is_identity());
    CHECK(reference.last().id == a);
}

TEST(drop_front_removes_leading_segments) {
    const Reference reference = parsed("a.b.c");
    CHECK(reference.drop_front(0) == reference);
    CHECK(reference.drop_front(1) == parsed("b.c"));
    CHECK(reference.drop_front(2) == parsed("c"));
    CHECK(reference.drop_front(3).empty());
    CHECK(reference.drop_front(10).empty());
}

TEST(tail_is_drop_front_of_one) {
    for (const char* text : {"a", "a.b", "a.b.c"}) {
        const Reference reference = parsed(text);
        CHECK(reference.tail() == reference.drop_front(1));
    }
    CHECK(Reference().drop_front(1).empty());
}

TEST(with_head_replaces_only_the_first_segment) {
    const Uuid a = Uuid::generate();
    const Reference reference = parsed("leg.foot.width");
    const Reference replaced = reference.with_head(Reference::Segment::make_identity(a));
    CHECK(replaced.size() == 3);
    CHECK(replaced.head().is_identity());
    CHECK(replaced.head().id == a);
    CHECK(replaced.tail() == reference.tail());
    CHECK(replaced.to_string() == "@" + a.str() + ".foot.width");
}

TEST(with_head_on_a_single_segment_and_on_nothing) {
    const Uuid a = Uuid::generate();
    CHECK(parsed("w").with_head(Reference::Segment::make_identity(a)) == parsed("@" + a.str()));
    const Reference from_empty = Reference().with_head(Reference::Segment::make_name("x"));
    CHECK(from_empty.size() == 1);
    CHECK(from_empty.head().name == "x");
}

TEST(with_head_leaves_the_original_unchanged) {
    const Reference reference = parsed("a.b");
    (void)reference.with_head(Reference::Segment::make_name("z"));
    CHECK(reference == parsed("a.b"));
}
