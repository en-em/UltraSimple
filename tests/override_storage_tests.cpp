#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "cmd/session.hpp"
#include "core/document.hpp"
#include "core/pure_expression.hpp"
#include "core/reference.hpp"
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

// A target made of the ids of instances and an entity, and optionally a field
// name after them.
core::Reference ids_path(std::initializer_list<core::Uuid> ids, const char* field = nullptr) {
    std::vector<core::Reference::Segment> segments;
    for (const core::Uuid& id : ids) {
        segments.push_back(core::Reference::Segment::make_identity(id));
    }
    if (field != nullptr) {
        segments.push_back(core::Reference::Segment::make_name(field));
    }
    return core::Reference::from_segments(std::move(segments));
}

core::SubmodelOverride change(core::Reference target, std::string name, std::string expression) {
    return core::SubmodelOverride{std::move(target), std::move(name), std::move(expression)};
}

core::SubmodelHide hidden(core::Reference target, std::string name) {
    return core::SubmodelHide{std::move(target), std::move(name)};
}

std::string one_id(char digit) { return std::string(31, '0') + digit; }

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
    const core::Reference target = ids_path({core::Uuid::generate()});

    leg->set_override(target, "height", "1");
    leg->set_override(target, "height", "2");
    CHECK(leg->overrides().size() == 1);
    CHECK(leg->overrides().front().expression == "2");
    CHECK(leg->find_override(target) != nullptr);

    CHECK(leg->remove_override(target));
    CHECK(!leg->remove_override(target));
    CHECK(leg->overrides().empty());
}

TEST(different_targets_are_different_overrides) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    core::Submodel* leg = document.submodel(id);
    const core::Uuid a = core::Uuid::generate();
    const core::Uuid b = core::Uuid::generate();

    leg->set_override(ids_path({a}), "a", "1");
    leg->set_override(ids_path({a, b}), "a.b", "2");
    leg->set_override(ids_path({a}, "width"), "a.width", "3");
    leg->set_override(ids_path({b}, "width"), "b.width", "4");
    CHECK(leg->overrides().size() == 4);
    CHECK(leg->find_override(ids_path({a, b}))->expression == "2");
    CHECK(leg->find_override(ids_path({a}, "width"))->expression == "3");
}

TEST(a_target_must_be_identities_and_at_most_one_field_name) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    core::Submodel* leg = document.submodel(id);
    const core::Uuid a = core::Uuid::generate();

    bool empty_refused = false;
    try {
        leg->set_override(core::Reference(), "x", "1");
    } catch (const std::invalid_argument&) {
        empty_refused = true;
    }
    CHECK(empty_refused);

    bool name_refused = false;
    try {
        leg->set_override(
            core::Reference::from_segments({core::Reference::Segment::make_name("height")}), "x",
            "1");
    } catch (const std::invalid_argument&) {
        name_refused = true;
    }
    CHECK(name_refused);

    bool field_hide_refused = false;
    try {
        leg->hide(ids_path({a}, "width"), "x");
    } catch (const std::invalid_argument&) {
        field_hide_refused = true;
    }
    CHECK(field_hide_refused);
    CHECK(leg->overrides().empty());
    CHECK(leg->hides().empty());
}

TEST(a_shape_can_be_hidden_and_shown_once) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    core::Submodel* leg = document.submodel(id);
    const core::Reference shape = ids_path({core::Uuid::generate(), core::Uuid::generate()});

    CHECK(leg->hide(shape, "foot.toe"));
    CHECK(!leg->hide(shape, "foot.toe"));
    CHECK(leg->is_hidden(shape));
    CHECK(leg->hides().size() == 1);

    CHECK(leg->show(shape));
    CHECK(!leg->show(shape));
    CHECK(!leg->is_hidden(shape));
}

TEST(multilevel_overrides_and_hides_survive_a_snapshot_and_the_file_text) {
    core::Document document;
    const core::Uuid system = document.coordinate_system_ids().front();
    const core::Uuid width = document.add_parameter("w", "2");
    const core::Uuid id = document.add_submodel("leg", "leg.usm", system);
    const core::Uuid instance = core::Uuid::generate();
    const core::Uuid parameter = core::Uuid::generate();
    const core::Uuid shape = core::Uuid::generate();
    const std::string expression = "@" + width.str() + " / 2";
    core::Submodel* leg = document.submodel(id);
    leg->set_override(ids_path({instance, parameter}), "foot.height", expression);
    leg->set_override(ids_path({instance, shape}, "width"), "foot.toe.width", "3");
    leg->hide(ids_path({instance, shape}), "foot.toe");

    const io::FileData data = io::snapshot(document);
    CHECK(data.submodels.size() == 1);
    CHECK(data.submodels.front().overrides.size() == 2);
    CHECK(data.submodels.front().overrides.front().target ==
          "@" + instance.str() + ".@" + parameter.str());
    CHECK(data.submodels.front().overrides.back().target ==
          "@" + instance.str() + ".@" + shape.str() + ".width");
    CHECK(io::parse_json_text(io::to_json_text(data)) == data);

    const io::LoadResult loaded = io::build_document(data);
    CHECK(loaded.warnings.empty());
    const core::Submodel* again = loaded.document.submodel(id);
    CHECK(again != nullptr);
    if (again != nullptr) {
        CHECK(again->overrides().size() == 2);
        CHECK(again->hides().size() == 1);
        CHECK(again->find_override(ids_path({instance, parameter})) != nullptr);
        CHECK(again->find_override(ids_path({instance, shape}, "width")) != nullptr);
        CHECK(again->is_hidden(ids_path({instance, shape})));
        if (again->find_override(ids_path({instance, parameter})) != nullptr) {
            CHECK(again->find_override(ids_path({instance, parameter}))->expression ==
                  expression);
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

TEST(a_malformed_target_is_a_load_error_with_its_path) {
    CHECK(error_path(file_with_submodel(
              R"(,"overrides":[{"target":"zz","name":"h","expr":"1"}])")) ==
          "submodels[0].overrides[0].target");
    CHECK(error_path(file_with_submodel(
              R"(,"overrides":[{"target":"@zz","name":"h","expr":"1"}])")) ==
          "submodels[0].overrides[0].target");
    CHECK(error_path(file_with_submodel(
              R"(,"overrides":[{"target":"00000000000000000000000000000002","name":"h","expr":"1"}])")) ==
          "submodels[0].overrides[0].target");
    CHECK(error_path(file_with_submodel(
              R"(,"hidden":[{"target":"@00000000000000000000000000000002.width","name":"f"}])")) ==
          "submodels[0].hidden[0].target");
}

TEST(a_missing_field_is_a_load_error_with_its_path) {
    const std::string rest =
        R"(,"overrides":[{"target":"@00000000000000000000000000000002","name":"a","expr":"1"},)"
        R"({"target":"@00000000000000000000000000000003","name":"b"}])";
    CHECK(error_path(file_with_submodel(rest)) == "submodels[0].overrides[1].expr");
    CHECK(error_path(file_with_submodel(R"(,"hidden":[{"name":"foot"}])")) ==
          "submodels[0].hidden[0].target");
}

TEST(a_list_that_is_not_an_array_is_a_load_error) {
    CHECK(error_path(file_with_submodel(R"(,"hidden":{})")) == "submodels[0].hidden");
    CHECK(error_path(file_with_submodel(R"(,"overrides":"x")")) == "submodels[0].overrides");
}

TEST(the_same_target_overridden_twice_loads_with_a_warning) {
    const std::string rest =
        R"(,"overrides":[{"target":"@00000000000000000000000000000002","name":"h","expr":"1"},)"
        R"({"target":"@00000000000000000000000000000002","name":"h","expr":"2"}])";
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
    document.submodel(id)->set_override(ids_path({core::Uuid::generate()}), "height", "1");
    document.submodel(id)->hide(ids_path({core::Uuid::generate()}), "foot");

    document.remove_entity(id);
    CHECK(document.submodel(id) == nullptr);
    CHECK(document.is_tombstoned(id));
    CHECK(io::snapshot(document).submodels.empty());
}

// ---- stale entries, found through the chain of files: top -> mid -> inner ----

namespace {

struct TempDir {
    std::filesystem::path path;

    TempDir()
        : path(std::filesystem::temp_directory_path() /
               ("ultrasimple_overrides_" + core::Uuid::generate().str())) {
        std::filesystem::create_directories(path);
    }
    ~TempDir() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

void run(cmd::Session& session, const std::string& line) {
    const cmd::Outcome outcome = session.execute_line(line);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, line + ": " + outcome.message);
    }
}

// inner.usm has the parameter k = 3 and the box b; mid.usm includes it as
// 'inner'. top.usm is written by write_top and includes mid.usm as 'mid'.
struct Models {
    TempDir dir;
    core::Uuid inner_instance;
    core::Uuid k;
    core::Uuid b;
};

void build_models(Models& models) {
    {
        cmd::Session inner(core::Document(), models.dir.path / "inner.usm");
        run(inner, "param k = 3");
        run(inner, "box b size=(1, 2, 3)");
        run(inner, "save");
        models.k = *inner.document().resolve("k");
        models.b = *inner.document().resolve("b");
    }
    {
        cmd::Session mid(core::Document(), models.dir.path / "mid.usm");
        run(mid, "sub inner");
        run(mid, "save");
        models.inner_instance = *mid.document().resolve("inner");
    }
}

void write_top(const Models& models, const std::vector<core::SubmodelOverride>& overrides,
               const std::vector<core::SubmodelHide>& hides) {
    core::Document top;
    const core::Uuid system = top.coordinate_system_ids().front();
    const core::Uuid mid = top.add_submodel("mid", "mid.usm", system);
    for (const core::SubmodelOverride& item : overrides) {
        top.submodel(mid)->set_override(item.target, item.name, item.expression);
    }
    for (const core::SubmodelHide& item : hides) {
        top.submodel(mid)->hide(item.target, item.name);
    }
    cmd::Session session(std::move(top), models.dir.path / "top.usm");
    run(session, "save");
}

void edit_file(const std::filesystem::path& file, std::initializer_list<const char*> lines) {
    cmd::Session session = cmd::Session::open(file);
    for (const char* line : lines) {
        run(session, line);
    }
    run(session, "save");
}

std::string warnings_of(const cmd::Session& session) {
    std::string all;
    for (const std::string& warning : session.load_warnings()) {
        all += warning + "\n";
    }
    return all;
}

}  // namespace

TEST(a_current_grandchild_override_dimension_and_hide_are_not_stale) {
    Models models;
    build_models(models);
    write_top(models,
              {change(ids_path({models.inner_instance, models.k}), "inner.k", "5"),
               change(ids_path({models.inner_instance, models.b}, "width"), "inner.b.width",
                      "2")},
              {hidden(ids_path({models.inner_instance, models.b}), "inner.b")});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().empty());
    CHECK(top.document().submodel_count() == 1);
    const core::Submodel* mid = top.document().submodel(top.document().submodel_ids().front());
    CHECK(mid != nullptr);
    if (mid != nullptr) {
        CHECK(mid->overrides().size() == 2);
        CHECK(mid->hides().size() == 1);
    }
}

TEST(a_parameter_that_stops_being_a_plain_number_makes_its_override_stale) {
    Models models;
    build_models(models);
    write_top(models, {change(ids_path({models.inner_instance, models.k}), "inner.k", "5")}, {});
    edit_file(models.dir.path / "inner.usm", {"param w = 2", "set k = w"});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().size() == 1);
    const std::string all = warnings_of(top);
    CHECK(contains(all, "override 'inner.k' is stale"));
    CHECK(contains(all, "parameter is no longer a plain number in inner.usm"));
    CHECK(contains(all, "kept, not applied"));
}

TEST(a_deleted_parameter_makes_its_override_stale) {
    Models models;
    build_models(models);
    write_top(models, {change(ids_path({models.inner_instance, models.k}), "inner.k", "5")}, {});
    edit_file(models.dir.path / "inner.usm", {"delete k force"});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().size() == 1);
    CHECK(contains(warnings_of(top), "parameter deleted in inner.usm"));
}

TEST(a_dimension_that_stops_being_a_plain_number_makes_its_override_stale) {
    Models models;
    build_models(models);
    write_top(models,
              {change(ids_path({models.inner_instance, models.b}, "width"), "inner.b.width",
                      "2")},
              {});
    edit_file(models.dir.path / "inner.usm", {"set b.width = k"});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().size() == 1);
    CHECK(contains(warnings_of(top), "field 'width' is no longer a plain number in inner.usm"));
}

TEST(a_dimension_that_is_changed_to_another_number_stays_overridable) {
    Models models;
    build_models(models);
    write_top(models,
              {change(ids_path({models.inner_instance, models.b}, "width"), "inner.b.width",
                      "2")},
              {});
    edit_file(models.dir.path / "inner.usm", {"set b.width = 4"});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().empty());
}

TEST(a_deleted_shape_makes_its_dimension_override_and_hide_stale) {
    Models models;
    build_models(models);
    write_top(models,
              {change(ids_path({models.inner_instance, models.b}, "width"), "inner.b.width",
                      "2")},
              {hidden(ids_path({models.inner_instance, models.b}), "inner.b")});
    edit_file(models.dir.path / "inner.usm", {"delete b"});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().size() == 2);
    const std::string all = warnings_of(top);
    CHECK(contains(all, "override 'inner.b.width' is stale: shape deleted in inner.usm"));
    CHECK(contains(all, "hide 'inner.b' is stale: shape deleted in inner.usm"));
}

TEST(a_deleted_instance_on_the_way_makes_the_entry_stale) {
    Models models;
    build_models(models);
    write_top(models, {change(ids_path({models.inner_instance, models.k}), "inner.k", "5")}, {});
    edit_file(models.dir.path / "mid.usm", {"delete inner force"});

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    CHECK(top.load_warnings().size() == 1);
    CHECK(contains(warnings_of(top), "submodel deleted in mid.usm"));
}

TEST(entries_of_an_unresolved_submodel_are_kept_and_not_called_stale) {
    Models models;
    build_models(models);
    write_top(models, {change(ids_path({models.inner_instance, models.k}), "inner.k", "5")}, {});
    std::error_code error;
    std::filesystem::remove(models.dir.path / "mid.usm", error);

    const cmd::Session top = cmd::Session::open(models.dir.path / "top.usm");
    const std::string all = warnings_of(top);
    CHECK(contains(all, "are kept and apply again when the file can be used"));
    CHECK(!contains(all, "stale"));
    CHECK(top.document().submodel(top.document().submodel_ids().front())->overrides().size() == 1);
}
