#include <string>

#include "core/document.hpp"
#include "core/pure_expression.hpp"
#include "io/file_data.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;

namespace {

const char* const kFileStart =
    R"({"format_version":1,"coordinate_systems":[{"id":"00000000000000000000000000000001","name":"origin","parent":null}],"submodels":[)";

const char* const kSubmodelStart =
    R"({"id":"00000000000000000000000000000004","name":"leg","path":"leg.usm","coordinate_system":"00000000000000000000000000000001")";

// A file with one submodel entry; `rest` is what follows the four required
// fields, such as an overrides list that starts with a comma.
std::string file_with_submodel(const std::string& rest) {
    return std::string(kFileStart) + kSubmodelStart + rest + "}]}";
}

// The path of the format error that loading `text` raises, or "no error".
std::string error_path(const std::string& text) {
    try {
        (void)io::build_document(io::parse_json_text(text));
    } catch (const io::FormatError& error) {
        return error.path();
    }
    return "no error";
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST(pure_expressions_have_no_references) {
    CHECK(core::is_pure_expression("3"));
    CHECK(core::is_pure_expression("-3"));
    CHECK(core::is_pure_expression("2*3"));
    CHECK(core::is_pure_expression("sqrt(4)"));
    CHECK(core::is_pure_expression("sin(30) + 1"));
    CHECK(core::is_pure_expression("(1 + 2) * 3"));
}

TEST(a_name_or_a_path_makes_an_expression_impure) {
    CHECK(!core::is_pure_expression("w"));
    CHECK(!core::is_pure_expression("w * 2"));
    CHECK(!core::is_pure_expression("leg.width"));
    CHECK(!core::is_pure_expression("@00000000000000000000000000000002 * 2"));
    CHECK(!core::is_pure_expression("sqrt(w)"));
}

TEST(text_that_does_not_parse_is_not_pure) {
    CHECK(!core::is_pure_expression(""));
    CHECK(!core::is_pure_expression("2 +"));
}

TEST(setting_an_override_again_replaces_it) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    core::Submodel* leg = document.submodel(id);
    const core::Uuid parameter = core::Uuid::generate();

    leg->set_override(parameter, "height", "1");
    leg->set_override(parameter, "height", "2");
    CHECK(leg->overrides().size() == 1);
    CHECK(leg->overrides().front().expression == "2");
    CHECK(leg->find_override(parameter) != nullptr);

    CHECK(leg->remove_override(parameter));
    CHECK(!leg->remove_override(parameter));
    CHECK(leg->overrides().empty());
}

TEST(a_shape_can_be_hidden_and_shown_once) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    core::Submodel* leg = document.submodel(id);
    const core::Uuid shape = core::Uuid::generate();

    CHECK(leg->hide(shape, "foot"));
    CHECK(!leg->hide(shape, "foot"));
    CHECK(leg->is_hidden(shape));
    CHECK(leg->hides().size() == 1);

    CHECK(leg->show(shape));
    CHECK(!leg->show(shape));
    CHECK(!leg->is_hidden(shape));
}

TEST(overrides_and_hides_survive_a_snapshot_and_the_file_text) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid width = document.add_parameter("w", "2");
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    const core::Uuid parameter = core::Uuid::generate();
    const core::Uuid shape = core::Uuid::generate();
    const std::string expression = "@" + width.str() + " / 2";
    document.submodel(id)->set_override(parameter, "height", expression);
    document.submodel(id)->hide(shape, "foot");

    const io::FileData data = io::snapshot(document);
    CHECK(io::parse_json_text(io::to_json_text(data)) == data);

    const io::LoadResult loaded = io::build_document(data);
    CHECK(loaded.warnings.empty());
    const core::Submodel* leg = loaded.document.submodel(id);
    CHECK(leg != nullptr);
    if (leg != nullptr) {
        CHECK(leg->overrides().size() == 1);
        CHECK(leg->hides().size() == 1);
        if (leg->overrides().size() == 1) {
            CHECK(leg->overrides().front().parameter == parameter);
            CHECK(leg->overrides().front().name == "height");
            CHECK(leg->overrides().front().expression == expression);
        }
        if (leg->hides().size() == 1) {
            CHECK(leg->hides().front().shape == shape);
            CHECK(leg->hides().front().name == "foot");
        }
    }
    CHECK(io::snapshot(loaded.document) == data);
}

TEST(saving_always_writes_both_lists) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    document.add_submodel("leg", "leg.usm", system);

    const std::string text = io::to_json_text(io::snapshot(document));
    CHECK(contains(text, "\"overrides\": []"));
    CHECK(contains(text, "\"hidden\": []"));
}

TEST(missing_lists_count_as_empty) {
    const io::LoadResult loaded =
        io::build_document(io::parse_json_text(file_with_submodel("")));
    CHECK(loaded.warnings.empty());
    CHECK(loaded.document.submodel_count() == 1);
    const core::Submodel* leg = loaded.document.submodel(loaded.document.submodel_ids().front());
    CHECK(leg != nullptr);
    if (leg != nullptr) {
        CHECK(leg->overrides().empty());
        CHECK(leg->hides().empty());
    }
}

TEST(a_malformed_id_is_a_load_error_with_its_path) {
    CHECK(error_path(file_with_submodel(
              R"(,"overrides":[{"parameter":"zz","name":"h","expr":"1"}])")) ==
          "submodels[0].overrides[0].parameter");
    CHECK(error_path(file_with_submodel(R"(,"hidden":[{"shape":"nope","name":"foot"}])")) ==
          "submodels[0].hidden[0].shape");
}

TEST(a_missing_field_is_a_load_error_with_its_path) {
    const std::string rest =
        R"(,"overrides":[{"parameter":"00000000000000000000000000000002","name":"a","expr":"1"},)"
        R"({"parameter":"00000000000000000000000000000003","name":"b"}])";
    CHECK(error_path(file_with_submodel(rest)) == "submodels[0].overrides[1].expr");
    CHECK(error_path(file_with_submodel(R"(,"hidden":[{"name":"foot"}])")) ==
          "submodels[0].hidden[0].shape");
}

TEST(a_list_that_is_not_an_array_is_a_load_error) {
    CHECK(error_path(file_with_submodel(R"(,"hidden":{})")) == "submodels[0].hidden");
    CHECK(error_path(file_with_submodel(R"(,"overrides":"x")")) == "submodels[0].overrides");
}

TEST(the_same_parameter_overridden_twice_loads_with_a_warning) {
    const std::string rest =
        R"(,"overrides":[{"parameter":"00000000000000000000000000000002","name":"h","expr":"1"},)"
        R"({"parameter":"00000000000000000000000000000002","name":"h","expr":"2"}])";
    const io::LoadResult loaded =
        io::build_document(io::parse_json_text(file_with_submodel(rest)));
    CHECK(loaded.warnings.size() == 1);
    const core::Submodel* leg = loaded.document.submodel(loaded.document.submodel_ids().front());
    CHECK(leg != nullptr);
    if (leg != nullptr) {
        CHECK(leg->overrides().size() == 1);
        if (leg->overrides().size() == 1) {
            CHECK(leg->overrides().front().expression == "1");
        }
    }
}

TEST(deleting_a_submodel_takes_its_overrides_and_hides_with_it) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    document.submodel(id)->set_override(core::Uuid::generate(), "height", "1");
    document.submodel(id)->hide(core::Uuid::generate(), "foot");

    document.remove_entity(id);
    CHECK(document.submodel(id) == nullptr);
    CHECK(document.is_tombstoned(id));
    CHECK(io::snapshot(document).submodels.empty());
}
