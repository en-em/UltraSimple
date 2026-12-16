#include <stdexcept>
#include <string>

#include "core/reference.hpp"
#include "core/uuid.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Reference;
using ultrasimple::core::Uuid;

namespace {

std::string ref(const Uuid& id) { return "@" + id.str(); }

Reference parsed(const std::string& text) {
    auto result = Reference::parse(text);
    if (!result.reference.has_value()) {
        throw std::runtime_error("could not parse '" + text + "': " + result.error);
    }
    return *result.reference;
}

std::string error_of(const std::string& text) {
    const auto result = Reference::parse(text);
    return result.reference.has_value() ? std::string() : result.error;
}

}  // namespace

TEST(a_plain_name_is_one_name_segment) {
    const Reference reference = parsed("w");
    CHECK(reference.size() == 1);
    CHECK(!reference.is_nested());
    CHECK(!reference.head().is_identity());
    CHECK(reference.head().name == "w");
    CHECK(reference.tail().empty());
}

TEST(a_dotted_name_has_a_head_and_a_tail) {
    const Reference reference = parsed("C1.height");
    CHECK(reference.size() == 2);
    CHECK(reference.is_nested());
    CHECK(reference.head().name == "C1");
    CHECK(reference.tail().size() == 1);
    CHECK(reference.tail().head().name == "height");
}

TEST(an_identity_segment_holds_the_parsed_id) {
    const Uuid id = Uuid::generate();
    const Reference reference = parsed(ref(id));
    CHECK(reference.size() == 1);
    CHECK(reference.head().is_identity());
    CHECK(reference.head().id == id);
    CHECK(reference.head().name.empty());
}

TEST(an_identity_in_upper_case_is_normalised) {
    const Uuid id = Uuid::generate();
    std::string upper = id.str();
    for (auto& c : upper) {
        if (c >= 'a' && c <= 'f') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    const Reference reference = parsed("@" + upper);
    CHECK(reference.head().id == id);
    CHECK(reference.to_string() == ref(id));
}

TEST(names_and_identities_can_be_mixed) {
    const Uuid a = Uuid::generate();
    const Reference name_then_id = parsed("leg." + ref(a));
    CHECK(!name_then_id.head().is_identity());
    CHECK(name_then_id.tail().head().is_identity());
    CHECK(name_then_id.tail().head().id == a);

    const Reference id_then_name = parsed(ref(a) + ".width");
    CHECK(id_then_name.head().is_identity());
    CHECK(id_then_name.tail().head().name == "width");
}

TEST(a_deep_path_keeps_every_segment) {
    const Uuid a = Uuid::generate();
    const Uuid b = Uuid::generate();
    const Uuid c = Uuid::generate();
    const Reference reference = parsed(ref(a) + "." + ref(b) + "." + ref(c));
    CHECK(reference.size() == 3);
    CHECK(reference.segments()[0].id == a);
    CHECK(reference.segments()[1].id == b);
    CHECK(reference.segments()[2].id == c);
    CHECK(reference.tail().size() == 2);
    CHECK(reference.tail().tail().size() == 1);
    CHECK(reference.tail().tail().head().id == c);
    CHECK(reference.tail().tail().tail().empty());
}

TEST(to_string_round_trips) {
    const Uuid a = Uuid::generate();
    const Uuid b = Uuid::generate();
    const std::string texts[] = {
        "w", "C1.height", "a.b.c", ref(a), ref(a) + ".height", "leg." + ref(b),
        ref(a) + "." + ref(b) + ".width",
    };
    for (const std::string& text : texts) {
        CHECK(parsed(text).to_string() == text);
        CHECK(parsed(parsed(text).to_string()) == parsed(text));
    }
}

TEST(references_compare_by_value) {
    const Uuid a = Uuid::generate();
    CHECK(parsed("a.b") == parsed("a.b"));
    CHECK(parsed("a.b") != parsed("a.c"));
    CHECK(parsed("a") != parsed("a.b"));
    CHECK(parsed(ref(a)) == parsed(ref(a)));
    CHECK(parsed(ref(a)) != parsed(ref(Uuid::generate())));
    CHECK(parsed("x") != parsed(ref(a)));
}

TEST(empty_text_is_rejected) {
    CHECK(!Reference::parse("").reference.has_value());
    CHECK(error_of("") == "malformed reference ''");
}

TEST(empty_segments_are_rejected) {
    for (const char* text : {".", ".a", "a.", "a..b", "a.b."}) {
        CHECK(!Reference::parse(text).reference.has_value());
        CHECK(error_of(text) == "malformed reference '" + std::string(text) + "'");
    }
}

TEST(a_malformed_identity_is_rejected_with_its_text) {
    CHECK(error_of("@") == "malformed UUID reference '@'");
    CHECK(error_of("@zzz") == "malformed UUID reference '@zzz'");
    CHECK(error_of("@1234") == "malformed UUID reference '@1234'");
    CHECK(error_of("a.@zzz") == "malformed UUID reference '@zzz'");
    CHECK(error_of("@" + Uuid::generate().str() + "0") .find("malformed UUID reference") == 0);
}

TEST(an_at_sign_inside_a_name_is_just_text) {
    const Reference reference = parsed("a@b");
    CHECK(!reference.head().is_identity());
    CHECK(reference.head().name == "a@b");
}

TEST(an_empty_reference_prints_nothing) {
    const Reference reference;
    CHECK(reference.empty());
    CHECK(reference.to_string().empty());
    CHECK(reference.tail().empty());
}
