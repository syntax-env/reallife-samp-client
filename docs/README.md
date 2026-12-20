# Documentation

Everything about the project lives here: what we've found, what we've done, what's next and how far along we are.
Agents should also read [`CLAUDE.md`](../CLAUDE.md) at the project root: environment, tools and gotchas.

| Document | Contents |
|---|---|
| [roadmap.md](roadmap.md) | Phases, milestones and their status. **What we'll do.** |
| [journal/](journal/) | Dated log of work done, findings and decisions, one file per entry. **What we've done.** |
| [progress-tracking.md](progress-tracking.md) | How progress is measured and reported to [decompilati.onl](https://decompilati.onl). **How far along we are.** |
| [binaries.md](binaries.md) | Analysis of the shipped binaries: debug info, symbols, layout, source tree |
| [toolchain.md](toolchain.md) | The original compiler, the development environment and compile flag recovery |
| [third-party.md](third-party.md) | Third-party libraries in the binary, where to source them and their verification status |

## Keeping the docs up to date

- **After each work session**, add an entry to [journal/](journal/README.md): what was done, what was learned, what was decided and why.
- **When a milestone changes state**, update [roadmap.md](roadmap.md).
- **When a finding changes**, such as a confirmed compile flag, update the reference doc it belongs to
  ([binaries.md](binaries.md), [toolchain.md](toolchain.md)) instead of only mentioning it in the journal.
  The journal records history; the reference docs record the current truth.
- Mark anything not yet verified as **unconfirmed**, and say how it could be verified.
