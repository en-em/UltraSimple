# PROJECT.md — UltraSimple (ME)

> Single source of truth for the UltraSimple project, split into several files. This file is
> the entry point: it holds the section map, how to use the document (§1) and the session
> protocol (§13). The other sections live under `docs/`, one file per section, and the decision
> log (§4) has one file per decision. Sections marked **TODO (user)** are for you to fill in;
> sections marked **TODO (design)** are open design questions we will resolve together.

---

## Where each section lives

Section numbers are unchanged, so references such as "§7.1" or "§17" still point to the same text.

| § | Title | File |
|---|-------|------|
| 1 | How to use this document | this file, below |
| 2 | Project overview | [docs/02-overview.md](docs/02-overview.md) |
| 3 | Functional requirements (clarified) | [docs/03-requirements.md](docs/03-requirements.md) |
| 4 | Decision log | [docs/04-decisions/README.md](docs/04-decisions/README.md) |
| 5 | Architecture | [docs/05-architecture.md](docs/05-architecture.md) |
| 6 | Override conflicts — resolved | [docs/06-override-conflicts.md](docs/06-override-conflicts.md) |
| 7 | Expression language | [docs/07-expression-language.md](docs/07-expression-language.md) |
| 8 | File format (version 1) | [docs/08-file-format.md](docs/08-file-format.md) |
| 9 | Editing | [docs/09-editing.md](docs/09-editing.md) |
| 10 | UI and toolkit | [docs/10-ui.md](docs/10-ui.md) |
| 11 | Build and tooling | [docs/11-build-and-tooling.md](docs/11-build-and-tooling.md) |
| 12 | Milestones | [docs/12-milestones.md](docs/12-milestones.md) |
| 13 | Session protocol | this file, below |
| 14 | Status | [docs/14-status.md](docs/14-status.md) |
| 15 | TODO (user) | [docs/15-todo-user.md](docs/15-todo-user.md) |
| 16 | Open design questions (TODO design) | [docs/16-open-questions.md](docs/16-open-questions.md) |
| 17 | Known limitations | [docs/17-known-limitations.md](docs/17-known-limitations.md) |

---

## 1. How to use this document

- This file and the files under `docs/` carry all context between sessions. Each session begins
  by reading this file, then the sections the task needs: §14 Status always, and the decisions
  and sections named by the issue being worked on.
- At the end of a session, the "Status" (§14) and the decision log (§4) are updated.
- Do not delete resolved decisions; add a new file to `docs/04-decisions/` and a row to its
  index so history is preserved. A decision that replaces another sets the status of the old one
  to "Superseded by Dn".
- The spec in these files is the authoritative, clarified version. The original `zz.md` is
  superseded.
- Work items are tracked on GitHub: milestones for the roadmap and issues for tasks and open
  design questions (see §12 and §16). These files keep the spec and the decision log; an issue
  links to a decision by its D-number, and a decision is recorded here when an issue is settled.
- Parts of the text describe designed but unbuilt behaviour; they are marked **Planned**.

---

## 13. Session protocol

- Start: read this file and the sections the task needs; state the goal for the session.
- During: resolve open TODOs; add decisions to §4 (one file per decision, plus its index row).
- End: update §14 Status in `docs/14-status.md`; commit the changed files.
