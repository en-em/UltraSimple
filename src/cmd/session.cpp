#include "cmd/session.hpp"

#include <algorithm>
#include <iomanip>
#include <memory>
#include <sstream>
#include <system_error>
#include <variant>

#include "cmd/appearance.hpp"
#include "cmd/attribute_text.hpp"
#include "cmd/command_parser.hpp"
#include "cmd/file_child_source.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// A command that cannot be carried out; the message is shown to the user.
class EditError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

const std::vector<std::string> kZeros{"0", "0", "0"};
const std::vector<std::string> kOnes{"1", "1", "1"};

std::string format_number(double value) {
    std::ostringstream stream;
    stream << std::setprecision(12) << value;
    return stream.str();
}

std::string joined(const std::vector<std::string>& items, const std::string& separator) {
    std::string result;
    for (const std::string& item : items) {
        if (!result.empty()) {
            result += separator;
        }
        result += item;
    }
    return result;
}

// The folder of `file`, as an absolute path; empty if there is no file. The path
// is made absolute first: weakly_canonical leaves a relative path that does not
// exist yet relative on some platforms, which would lose the folder.
std::filesystem::path directory_of(const std::filesystem::path& file) {
    if (file.empty()) {
        return {};
    }
    std::error_code error;
    const std::filesystem::path made_absolute = std::filesystem::absolute(file, error);
    if (error) {
        return file.parent_path();
    }
    error.clear();
    const std::filesystem::path full = std::filesystem::weakly_canonical(made_absolute, error);
    return (error ? made_absolute : full).parent_path();
}

// The source of the files of the model's submodels; none if the model has no
// file, since relative paths then have no folder to start from.
std::shared_ptr<core::ChildSource> make_children(const std::filesystem::path& folder,
                                                 const std::filesystem::path& file) {
    if (folder.empty()) {
        return nullptr;
    }
    return std::make_shared<FileChildSource>(folder / file.filename());
}

// Expression text as typed -> identity form for storage. Throws EditError for
// a name that is unknown or ambiguous, or a submodel that cannot be used.
std::string stored(const core::Document& document, core::ChildSource* children,
                   const std::string& text) {
    const core::RewriteResult rewritten = core::to_identity_form(document, text, children);
    if (!rewritten.complete()) {
        throw EditError(joined(rewritten.unresolved, "; "));
    }
    return rewritten.text;
}

std::vector<std::string> stored(const core::Document& document, core::ChildSource* children,
                                const Vec3& values) {
    return {stored(document, children, values[0]), stored(document, children, values[1]),
            stored(document, children, values[2])};
}

std::string shown(const core::Document& document, core::ChildSource* children,
                  const std::string& text) {
    return core::to_display_form(document, text, children).text;
}

std::string shown_vector(const core::Document& document, core::ChildSource* children,
                         const std::vector<std::string>& values) {
    std::vector<std::string> parts;
    for (const std::string& value : values) {
        parts.push_back(shown(document, children, value));
    }
    return "(" + joined(parts, ", ") + ")";
}

// Every expression stored in an entity.
std::vector<std::string> expressions_of(const core::Document& document, const core::Uuid& id) {
    std::vector<std::string> result;
    if (const core::Parameter* parameter = document.parameter(id)) {
        result.push_back(parameter->source());
    } else if (const core::Shape* shape = document.shape(id)) {
        result = shape->dimensions();
        result.insert(result.end(), shape->position().begin(), shape->position().end());
    } else if (const core::CoordinateSystem* system = document.coordinate_system(id)) {
        result = system->shift();
        result.insert(result.end(), system->rotate().begin(), system->rotate().end());
    }
    return result;
}

// `root` and everything that cannot exist without it: shapes, submodels and
// child coordinate systems placed in it, and anything whose expressions refer
// to it or to something already in the set.
std::vector<core::Uuid> with_dependents(const core::Document& document, const core::Uuid& root) {
    std::vector<core::Uuid> all = document.parameter_ids();
    all.insert(all.end(), document.shape_ids().begin(), document.shape_ids().end());
    all.insert(all.end(), document.coordinate_system_ids().begin(),
               document.coordinate_system_ids().end());
    all.insert(all.end(), document.submodel_ids().begin(), document.submodel_ids().end());

    std::vector<core::Uuid> result{root};
    const auto in_result = [&result](const core::Uuid& id) {
        return std::find(result.begin(), result.end(), id) != result.end();
    };

    for (bool changed = true; changed;) {
        changed = false;
        for (const core::Uuid& id : all) {
            if (in_result(id)) {
                continue;
            }
            bool depends = false;
            if (const core::CoordinateSystem* system = document.coordinate_system(id)) {
                depends = system->parent().has_value() && in_result(*system->parent());
            } else if (const core::Shape* shape = document.shape(id)) {
                depends = in_result(shape->coordinate_system());
            } else if (const core::Submodel* instance = document.submodel(id)) {
                depends = in_result(instance->coordinate_system());
            }
            for (const std::string& text : expressions_of(document, id)) {
                for (const core::Uuid& member : result) {
                    if (text.find("@" + member.str()) != std::string::npos) {
                        depends = true;
                    }
                }
            }
            if (depends) {
                result.push_back(id);
                changed = true;
            }
        }
    }
    return result;
}

std::string kind_label(const core::Document& document, const core::Uuid& id) {
    if (document.parameter(id) != nullptr) {
        return "parameter";
    }
    if (document.shape(id) != nullptr) {
        return "shape";
    }
    if (document.submodel(id) != nullptr) {
        return "submodel";
    }
    return "coordinate system";
}

const char* const kHelpText =
    "Commands:\n"
    "  param [name] = expression\n"
    "  box [name] [size=(w, h, d)] [position=(x, y, z)] [in=cs] [color=#rrggbb] [opacity=0..1]\n"
    "  cs [name] [parent=cs] [identity | shift=(x, y, z) rotate=(rx, ry, rz)]\n"
    "  sub name [path] [in=cs]        (add another model; path defaults to name.usm and is\n"
    "                                  relative to the folder of this model's file)\n"
    "  set target = expression        (target: param, or name.field)\n"
    "  set name.field = (e1, e2, e3)  (vector fields: size, position, shift, rotate)\n"
    "  attr [shape.]key = value       (free text; \"...\" keeps leading or trailing spaces)\n"
    "  unattr [shape.]key             (no shape: an attribute of the model)\n"
    "  rename old new\n"
    "  delete name [force]\n"
    "  move shape to cs\n"
    "  use cs                         (where new shapes and systems go)\n"
    "  list | undo | redo | save | quit | help\n"
    "Fields: box: width height depth size position color opacity; cs: shift rotate.\n"
    "Expressions can read from a submodel: leg.height, or leg.foot.width.";

}  // namespace

Session Session::open(const std::filesystem::path& file, NamePrefixes prefixes) {
    try {
        const std::string text = io::read_text_file(file);
        io::LoadResult loaded = io::build_document(io::parse_json_text(text));
        Session session(std::move(loaded.document), file, std::move(prefixes),
                        std::move(loaded.warnings));
        for (const UnresolvedSubmodel& item : session.unresolved_submodels()) {
            session.load_warnings_.push_back("submodel '" + item.name + "': " + item.path + ": " +
                                             item.reason);
            // Overrides and hides of a submodel that cannot be used are kept.
            const core::Submodel* instance = session.document_.submodel(item.id);
            if (instance != nullptr &&
                (!instance->overrides().empty() || !instance->hides().empty())) {
                session.load_warnings_.push_back(
                    "submodel '" + item.name + "': " +
                    std::to_string(instance->overrides().size()) + " override(s) and " +
                    std::to_string(instance->hides().size()) +
                    " hide(s) are kept and apply again when the file can be used");
            }
        }
        if (!session.base_directory_.empty()) {
            for (const StaleEntry& entry :
                 find_stale(session.document_, session.base_directory_ / file.filename())) {
                session.load_warnings_.push_back(
                    "submodel '" + entry.submodel_name + "': " +
                    (entry.is_hide ? "hide '" : "override '") + entry.label +
                    "' is stale: " + entry.reason + " (kept, not applied)");
            }
        }
        return session;
    } catch (const std::exception& error) {
        throw SessionError(file.string() + ": " + error.what());
    }
}

Session::Session(core::Document document, std::filesystem::path file, NamePrefixes prefixes,
                 std::vector<std::string> load_warnings)
    : document_(std::move(document)),
      file_(std::move(file)),
      base_directory_(directory_of(file_)),
      children_(make_children(base_directory_, file_)),
      prefixes_(std::move(prefixes)),
      load_warnings_(std::move(load_warnings)),
      saved_(io::snapshot(document_)) {
    current_ = root_coordinate_system();
}

bool Session::dirty() const { return !(io::snapshot(document_) == saved_); }

Outcome Session::execute(const Command& command) {
    return std::visit([this](const auto& typed) { return run(typed); }, command);
}

Outcome Session::execute_line(std::string_view line) {
    const ParseOutcome parsed = parse_line(line);
    if (!parsed.ok()) {
        return Outcome::failure(parsed.error);
    }
    if (!parsed.command.has_value()) {
        return Outcome::success();
    }
    return execute(*parsed.command);
}

core::Uuid Session::root_coordinate_system() const {
    for (const core::Uuid& id : document_.coordinate_system_ids()) {
        const core::CoordinateSystem* system = document_.coordinate_system(id);
        if (system != nullptr && !system->parent().has_value()) {
            return id;
        }
    }
    return core::Uuid();
}

core::Uuid Session::require_current() const {
    if (current_.is_nil() || document_.coordinate_system(current_) == nullptr) {
        throw EditError("the model has no coordinate system to place this in");
    }
    return current_;
}

core::Uuid Session::find_coordinate_system(const std::string& name) const {
    const core::Uuid id = document_.resolve_or_throw(name);
    if (document_.coordinate_system(id) == nullptr) {
        throw EditError("'" + name + "' is not a coordinate system");
    }
    return id;
}

std::string Session::new_name(const std::optional<std::string>& given, NameKind kind) const {
    if (given.has_value()) {
        if (document_.name_is_taken(*given)) {
            throw EditError("the name '" + *given + "' is already used");
        }
        return *given;
    }
    return generate_name(prefixes_, kind, [this](std::string_view name) {
        return document_.name_is_taken(name);
    });
}

void Session::restore(const io::FileData& data) {
    io::LoadResult loaded = io::build_document(data);
    document_ = std::move(loaded.document);
    if (current_.is_nil() || document_.coordinate_system(current_) == nullptr) {
        current_ = root_coordinate_system();
    }
}

Outcome Session::edit(const std::function<std::string()>& apply) {
    io::FileData before = io::snapshot(document_);
    const core::Uuid current_before = current_;
    try {
        std::string message = apply();
        reject_new_references_to_unresolved(before);
        core::ModelEvaluator evaluator(document_, children_.get());
        const core::EvaluationReport report = evaluator.evaluate();
        if (!report.ok()) {
            throw EditError("the model would no longer evaluate: " +
                            report.problems.front().message);
        }
        undo_.push_back(std::move(before));
        redo_.clear();
        return Outcome::success(std::move(message));
    } catch (const std::exception& error) {
        restore(before);
        current_ = current_before;
        return Outcome::failure(error.what());
    }
}

Outcome Session::run(const ParamCommand& command) {
    return edit([&]() {
        const std::string expression = stored(document_, children_.get(), command.expression);
        const std::string name = new_name(command.name, NameKind::Parameter);
        document_.add_parameter(name, expression);
        return "Created parameter " + name;
    });
}

Outcome Session::run(const BoxCommand& command) {
    return edit([&]() {
        const core::Uuid system =
            command.in.has_value() ? find_coordinate_system(*command.in) : require_current();
        const std::vector<std::string> size =
            command.size.has_value() ? stored(document_, children_.get(), *command.size) : kOnes;
        const std::vector<std::string> position =
            command.position.has_value() ? stored(document_, children_.get(), *command.position)
                                         : kZeros;
        const std::string name = new_name(command.name, NameKind::Box);

        const core::Uuid id = document_.add_shape(name, core::PrimitiveType::Box, system);
        core::Shape* shape = document_.shape(id);
        shape->set_dimensions(size);
        shape->set_position(position);
        if (command.color.has_value()) {
            shape->set_color(*command.color);
        }
        if (command.opacity.has_value()) {
            shape->set_opacity(*command.opacity);
        }
        return "Created box " + name;
    });
}

Outcome Session::run(const CoordinateSystemCommand& command) {
    return edit([&]() {
        const core::Uuid parent = command.parent.has_value()
                                      ? find_coordinate_system(*command.parent)
                                      : require_current();
        const bool plain = command.identity;
        const std::vector<std::string> shift =
            (!plain && command.shift.has_value()) ? stored(document_, children_.get(), *command.shift)
                                                  : kZeros;
        const std::vector<std::string> rotate =
            (!plain && command.rotate.has_value())
                ? stored(document_, children_.get(), *command.rotate)
                : kZeros;
        const std::string name = new_name(command.name, NameKind::CoordinateSystem);

        const core::Uuid id = document_.add_coordinate_system(name, parent);
        core::CoordinateSystem* system = document_.coordinate_system(id);
        system->set_shift(shift);
        system->set_rotate(rotate);
        return "Created coordinate system " + name;
    });
}

Outcome Session::run(const SetCommand& command) {
    return edit([&]() -> std::string {
        const std::string* scalar = std::get_if<std::string>(&command.value);
        const Vec3* vector = std::get_if<Vec3>(&command.value);
        const std::size_t dot = command.target.find('.');

        if (dot == std::string::npos) {
            const core::Uuid id = document_.resolve_or_throw(command.target);
            core::Parameter* parameter = document_.parameter(id);
            if (parameter == nullptr) {
                throw EditError("'" + command.target + "' is a " + kind_label(document_, id) +
                                "; set one of its fields with 'set " + command.target +
                                ".field = ...'");
            }
            if (scalar == nullptr) {
                throw EditError("a parameter takes a single expression, not three values");
            }
            parameter->set_source(stored(document_, children_.get(), *scalar));
            return "Set " + command.target;
        }

        const std::string base = command.target.substr(0, dot);
        const std::string field = command.target.substr(dot + 1);
        const core::Uuid id = document_.resolve_or_throw(base);

        const auto need_scalar = [&]() -> const std::string& {
            if (scalar == nullptr) {
                throw EditError(field + " takes a single value, not three");
            }
            return *scalar;
        };
        const auto need_vector = [&]() -> const Vec3& {
            if (vector == nullptr) {
                throw EditError(field + " takes three values, for example (1, 2, 3)");
            }
            return *vector;
        };

        if (core::Shape* shape = document_.shape(id)) {
            static const char* const kDimensionNames[] = {"width", "height", "depth"};
            for (std::size_t i = 0; i < 3; ++i) {
                if (field == kDimensionNames[i]) {
                    std::vector<std::string> dimensions = shape->dimensions();
                    if (dimensions.size() != 3) {
                        throw EditError("'" + base + "' does not have three dimensions");
                    }
                    dimensions[i] = stored(document_, children_.get(), need_scalar());
                    shape->set_dimensions(std::move(dimensions));
                    return "Set " + command.target;
                }
            }
            if (field == "size") {
                shape->set_dimensions(stored(document_, children_.get(), need_vector()));
            } else if (field == "position") {
                shape->set_position(stored(document_, children_.get(), need_vector()));
            } else if (field == "color") {
                const std::optional<std::string> color = normalize_color(need_scalar());
                if (!color.has_value()) {
                    throw EditError("color must look like #rrggbb, for example #ff8800");
                }
                shape->set_color(*color);
            } else if (field == "opacity") {
                const std::optional<double> opacity = parse_opacity(need_scalar());
                if (!opacity.has_value()) {
                    throw EditError("opacity must be a number from 0 to 1");
                }
                shape->set_opacity(*opacity);
            } else {
                throw EditError("a box has no field '" + field +
                                "' (width, height, depth, size, position, color, opacity)");
            }
            return "Set " + command.target;
        }

        if (core::CoordinateSystem* system = document_.coordinate_system(id)) {
            if (field == "shift") {
                system->set_shift(stored(document_, children_.get(), need_vector()));
            } else if (field == "rotate") {
                system->set_rotate(stored(document_, children_.get(), need_vector()));
            } else {
                throw EditError("a coordinate system has no field '" + field +
                                "' (shift, rotate)");
            }
            return "Set " + command.target;
        }

        throw EditError("a parameter has no fields; use 'set " + base + " = ...'");
    });
}

Outcome Session::run(const RenameCommand& command) {
    return edit([&]() {
        const core::Uuid id = document_.resolve_or_throw(command.from);
        if (document_.name_is_taken(command.to)) {
            throw EditError("the name '" + command.to + "' is already used");
        }
        document_.rename_entity(id, command.to);
        return "Renamed " + command.from + " to " + command.to;
    });
}

Outcome Session::run(const DeleteCommand& command) {
    std::vector<core::Uuid> doomed;
    try {
        const core::Uuid id = document_.resolve_or_throw(command.name);
        const core::CoordinateSystem* system = document_.coordinate_system(id);
        if (system != nullptr && !system->parent().has_value()) {
            throw EditError("'" + command.name +
                            "' is the root coordinate system and cannot be deleted");
        }
        doomed = with_dependents(document_, id);
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }

    std::vector<std::string> names;
    for (const core::Uuid& id : doomed) {
        names.push_back(document_.entity(id)->name());
    }

    if (doomed.size() > 1 && !command.force) {
        Outcome outcome = Outcome::failure(
            "Deleting '" + command.name + "' would also delete: " +
            joined(std::vector<std::string>(names.begin() + 1, names.end()), ", ") +
            ". Use 'delete " + command.name + " force' to go ahead.");
        outcome.confirmation_needed = true;
        return outcome;
    }

    return edit([&]() {
        for (const core::Uuid& id : doomed) {
            document_.remove_entity(id);
        }
        if (std::find(doomed.begin(), doomed.end(), current_) != doomed.end()) {
            current_ = root_coordinate_system();
        }
        return "Deleted " + joined(names, ", ");
    });
}

Outcome Session::run(const MoveCommand& command) {
    return edit([&]() {
        const core::Uuid shape_id = document_.resolve_or_throw(command.shape);
        core::Shape* shape = document_.shape(shape_id);
        if (shape == nullptr) {
            throw EditError("'" + command.shape + "' is a " + kind_label(document_, shape_id) +
                            ", not a shape");
        }
        shape->set_coordinate_system(find_coordinate_system(command.coordinate_system));
        return "Moved " + command.shape + " to " + command.coordinate_system;
    });
}

Outcome Session::run(const UseCommand& command) {
    try {
        current_ = find_coordinate_system(command.coordinate_system);
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }
    return Outcome::success("New shapes and coordinate systems now go in " +
                            command.coordinate_system);
}

Outcome Session::run(const ListCommand&) {
    core::ChildSource* children = children_.get();
    core::ModelEvaluator evaluator(document_, children);
    const bool evaluated = evaluator.evaluate().ok();
    std::ostringstream out;

    out << "Coordinate systems:\n";
    for (const core::Uuid& id : document_.coordinate_system_ids()) {
        const core::CoordinateSystem* system = document_.coordinate_system(id);
        out << "  " << system->name();
        if (system->parent().has_value()) {
            const core::NamedEntity* parent = document_.entity(*system->parent());
            out << " (in " << (parent != nullptr ? parent->name() : std::string("?")) << ")"
                << " shift=" << shown_vector(document_, children, system->shift())
                << " rotate=" << shown_vector(document_, children, system->rotate());
        }
        if (id == current_) {
            out << "  [current]";
        }
        out << '\n';
    }

    out << "Parameters:\n";
    for (const core::Uuid& id : document_.parameter_ids()) {
        const core::Parameter* parameter = document_.parameter(id);
        out << "  " << parameter->name() << " = " << shown(document_, children, parameter->source());
        if (evaluated) {
            const std::optional<double> value = evaluator.parameter_value(id);
            if (value.has_value()) {
                out << "  ->  " << format_number(*value);
            }
        }
        out << '\n';
    }

    out << "Shapes:\n";
    for (const core::Uuid& id : document_.shape_ids()) {
        const core::Shape* shape = document_.shape(id);
        const core::NamedEntity* system = document_.entity(shape->coordinate_system());
        out << "  " << shape->name() << " (" << io::primitive_name(shape->type()) << ") in "
            << (system != nullptr ? system->name() : std::string("?"))
            << " size=" << shown_vector(document_, children, shape->dimensions())
            << " position=" << shown_vector(document_, children, shape->position())
            << " color=" << shape->color() << " opacity=" << format_number(shape->opacity())
            << '\n';
        for (const auto& [key, value] : shape->attributes()) {
            out << "    " << key << " = " << format_attribute_value(value) << '\n';
        }
    }

    if (document_.submodel_count() > 0) {
        const std::vector<UnresolvedSubmodel> unresolved = unresolved_submodels();
        out << "Submodels:\n";
        for (const core::Uuid& id : document_.submodel_ids()) {
            const core::Submodel* instance = document_.submodel(id);
            const core::NamedEntity* system = document_.entity(instance->coordinate_system());
            std::string note;
            for (const UnresolvedSubmodel& item : unresolved) {
                if (item.id == id) {
                    note = ", unresolved: " + item.reason;
                }
            }
            out << "  " << instance->name() << " (submodel" << note << ") -> "
                << instance->path() << " in "
                << (system != nullptr ? system->name() : std::string("?")) << '\n';
        }
    }

    if (!document_.attributes().empty()) {
        out << "Attributes:\n";
        for (const auto& [key, value] : document_.attributes()) {
            out << "  " << key << " = " << format_attribute_value(value) << '\n';
        }
    }

    std::string text = out.str();
    if (!text.empty() && text.back() == '\n') {
        text.pop_back();
    }
    return Outcome::success(std::move(text));
}

Outcome Session::run(const UndoCommand&) {
    if (undo_.empty()) {
        return Outcome::failure("nothing to undo");
    }
    io::FileData now = io::snapshot(document_);
    io::FileData previous = std::move(undo_.back());
    undo_.pop_back();
    try {
        restore(previous);
    } catch (const std::exception& error) {
        undo_.push_back(std::move(previous));
        return Outcome::failure(std::string("cannot undo: ") + error.what());
    }
    redo_.push_back(std::move(now));
    return Outcome::success("Undone");
}

Outcome Session::run(const RedoCommand&) {
    if (redo_.empty()) {
        return Outcome::failure("nothing to redo");
    }
    io::FileData now = io::snapshot(document_);
    io::FileData next = std::move(redo_.back());
    redo_.pop_back();
    try {
        restore(next);
    } catch (const std::exception& error) {
        redo_.push_back(std::move(next));
        return Outcome::failure(std::string("cannot redo: ") + error.what());
    }
    undo_.push_back(std::move(now));
    return Outcome::success("Redone");
}

Outcome Session::run(const SaveCommand&) {
    if (file_.empty()) {
        return Outcome::failure("there is no file to save to");
    }
    try {
        io::FileData data = io::snapshot(document_);
        io::write_text_file_atomic(file_, io::to_json_text(data));
        saved_ = std::move(data);
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }
    return Outcome::success("Saved " + file_.string());
}

Outcome Session::run(const QuitCommand&) {
    Outcome outcome = Outcome::success();
    outcome.quit = true;
    return outcome;
}

Outcome Session::run(const HelpCommand&) { return Outcome::success(kHelpText); }

}  // namespace ultrasimple::cmd
