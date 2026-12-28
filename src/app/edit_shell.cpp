#include "app/edit_shell.hpp"

#include <cctype>
#include <variant>
#include <vector>

#include "cmd/command_parser.hpp"
#include "cmd/edit_support.hpp"

namespace ultrasimple::app {
namespace {

bool is_yes(const std::string& answer) {
    std::string lower;
    for (const char c : answer) {
        if (std::isspace(static_cast<unsigned char>(c)) == 0) {
            lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return lower == "y" || lower == "yes";
}

bool changes_the_model(const cmd::Command& command) {
    return !(std::holds_alternative<cmd::ListCommand>(command) ||
             std::holds_alternative<cmd::HelpCommand>(command) ||
             std::holds_alternative<cmd::SaveCommand>(command) ||
             std::holds_alternative<cmd::QuitCommand>(command) ||
             std::holds_alternative<cmd::OpenCommand>(command));
}

void finish(const cmd::Outcome& outcome, const cmd::Command& command,
            EditShell::Result& result) {
    if (!outcome.ok) {
        result.lines.push_back({EditShell::Kind::Error, outcome.message});
    } else if (!outcome.message.empty()) {
        result.lines.push_back({EditShell::Kind::Output, outcome.message});
    }
    result.quit = outcome.quit;
    result.changed = outcome.ok && changes_the_model(command);
    result.open_window = outcome.open_window;
}

}  // namespace

EditShell::Result EditShell::submit(const std::string& line) {
    Result result;

    if (pending_.has_value()) {
        cmd::Command forced = *pending_;
        pending_.reset();
        if (!is_yes(line)) {
            result.lines.push_back({Kind::Output, "Nothing was deleted."});
            return result;
        }
        if (cmd::DeleteCommand* deletion = std::get_if<cmd::DeleteCommand>(&forced)) {
            deletion->force = true;
        }
        finish(session_.execute(forced), forced, result);
        return result;
    }

    const cmd::ParseOutcome parsed = cmd::parse_line(line);
    if (!parsed.ok()) {
        result.lines.push_back({Kind::Error, parsed.error});
        return result;
    }
    if (!parsed.command.has_value()) {
        return result;
    }

    const bool is_quit = std::holds_alternative<cmd::QuitCommand>(*parsed.command);
    if (is_quit && session_.dirty() && !quit_warned_) {
        // Name the files when there are some: a command can change a model other
        // than the one being edited.
        const std::vector<std::string> files = session_.unsaved_files();
        const std::string where = files.empty() ? std::string() : " in " + cmd::joined(files, ", ");
        result.lines.push_back(
            {Kind::Output,
             "You have unsaved changes" + where +
                 ". Type 'save' to keep them, or 'quit' again to leave without saving."});
        quit_warned_ = true;
        return result;
    }
    if (!is_quit) {
        quit_warned_ = false;
    }

    const cmd::Outcome outcome = session_.execute(*parsed.command);
    if (outcome.confirmation_needed) {
        result.lines.push_back({Kind::Question, outcome.message + "\nDelete them too? [y/N]"});
        result.awaiting_answer = true;
        pending_ = *parsed.command;
        return result;
    }
    finish(outcome, *parsed.command, result);
    return result;
}

EditShell::Result EditShell::decline() {
    Result result;
    pending_.reset();
    result.lines.push_back({Kind::Output, "Nothing was deleted."});
    return result;
}

}  // namespace ultrasimple::app
