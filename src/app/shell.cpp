#include "app/shell.hpp"

#include <istream>
#include <ostream>

#include "app/cli.hpp"
#include "app/edit_shell.hpp"

namespace ultrasimple::app {
namespace {

// Prints what the shell returned the way the terminal always has: messages on
// `out`, errors on `err` with a prefix, and a question without a final newline
// so that the answer is typed after it.
void print(const EditShell::Result& result, std::ostream& out, std::ostream& err) {
    for (const EditShell::Line& line : result.lines) {
        switch (line.kind) {
            case EditShell::Kind::Output:
                out << line.text << '\n';
                break;
            case EditShell::Kind::Error:
                err << "error: " << line.text << '\n';
                break;
            case EditShell::Kind::Question:
                out << line.text << ' ' << std::flush;
                break;
        }
    }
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
        if (!outcome.open_window.empty()) {
            err << script_name << ':' << number
                << ": error: open needs the graphical window; a script cannot open one\n";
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
    EditShell shell(session);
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

        EditShell::Result result = shell.submit(line);
        if (!result.open_window.empty()) {
            result.lines.clear();
            result.lines.push_back(
                {EditShell::Kind::Error,
                 "open needs the graphical window; the terminal cannot open one"});
        }
        print(result, out, err);
        if (result.quit) {
            return kExitOk;
        }

        if (result.awaiting_answer) {
            std::string answer;
            result = std::getline(in, answer) ? shell.submit(answer) : shell.decline();
            print(result, out, err);
            if (result.quit) {
                return kExitOk;
            }
        }
    }
}

}  // namespace ultrasimple::app
