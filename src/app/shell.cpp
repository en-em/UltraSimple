#include "app/shell.hpp"

#include <cctype>
#include <istream>
#include <ostream>
#include <variant>

#include "app/cli.hpp"
#include "cmd/command_parser.hpp"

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

}  // namespace

int run_script(cmd::Session& session, std::istream& script, const std::string& script_name,
               std::ostream& out, std::ostream& err) {
    std::string line;
    std::size_t number = 0;
    while (std::getline(script, line)) {
        ++number;
        const cmd::Outcome outcome = session.execute_line(line);
        if (!outcome.ok) {
            err << script_name << ':' << number << ": error: " << outcome.message << '\n';
            if (session.dirty()) {
                err << "note: changes made before the error were not saved\n";
            }
            return kExitScript;
        }
        if (!outcome.message.empty()) {
            out << outcome.message << '\n';
        }
        if (outcome.quit) {
            break;
        }
    }
    if (session.dirty()) {
        out << "note: the script left unsaved changes (add 'save' to keep them)\n";
    }
    return kExitOk;
}

int run_edit(cmd::Session& session, std::istream& in, std::ostream& out, std::ostream& err) {
    bool quit_warned = false;
    std::string line;
    for (;;) {
        out << "> " << std::flush;
        if (!std::getline(in, line)) {
            out << '\n';
            if (session.dirty()) {
                out << "note: input ended; unsaved changes were discarded\n";
            }
            return kExitOk;
        }

        const cmd::ParseOutcome parsed = cmd::parse_line(line);
        if (!parsed.ok()) {
            err << "error: " << parsed.error << '\n';
            continue;
        }
        if (!parsed.command.has_value()) {
            continue;
        }

        const bool is_quit = std::holds_alternative<cmd::QuitCommand>(*parsed.command);
        if (is_quit && session.dirty() && !quit_warned) {
            out << "You have unsaved changes. Type 'save' to keep them, or 'quit' again to "
                   "leave without saving.\n";
            quit_warned = true;
            continue;
        }
        if (!is_quit) {
            quit_warned = false;
        }

        cmd::Outcome outcome = session.execute(*parsed.command);
        if (outcome.confirmation_needed) {
            out << outcome.message << "\nDelete them too? [y/N] " << std::flush;
            std::string answer;
            if (std::getline(in, answer) && is_yes(answer)) {
                cmd::Command forced = *parsed.command;
                if (cmd::DeleteCommand* deletion = std::get_if<cmd::DeleteCommand>(&forced)) {
                    deletion->force = true;
                }
                outcome = session.execute(forced);
            } else {
                out << "Nothing was deleted.\n";
                continue;
            }
        }

        if (!outcome.ok) {
            err << "error: " << outcome.message << '\n';
        } else if (!outcome.message.empty()) {
            out << outcome.message << '\n';
        }
        if (outcome.quit) {
            return kExitOk;
        }
    }
}

}  // namespace ultrasimple::app
