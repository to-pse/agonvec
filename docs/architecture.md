# Design commitments

Consolidate the common mechanisms of AGONOIDS and AGONZONE in one codebase.
Games own their rules, models and state. Support native 4:3 and 16:9 layouts
through shared display parameters. Use C and eZ80 assembly where needed.

Consumers select source modules, with no fixed binary ABI. Keep optional
code and storage in the owning module. Pin development dependencies as Git
submodules and ship complete source snapshots with releases.

## Startup and benchmark policy

One shared CLI and configuration layer resolves each setting at startup:
explicit CLI, then valid MOS environment value, then compiled default
(4:3 for aspect). Reject invalid explicit arguments. Fall back on missing,
invalid or unreadable environment values. Record the effective value and
its origin.

Keep the general environment reader independent of the setting list. Use
bounded caller-provided buffers. Check the actual returned name against the
entire requested name, ignoring ASCII case, then check type, length and
termination before accepting text. MOS can return a different variable on
a missing lookup and omit the terminator on an exact fit.

Platform, emulator, host OS and host architecture are independent user
declarations. Missing information stays unknown. No automatic detection
is planned for the initial implementation.

One benchmark system will cover control, measurement, CSV output and
analysis tools. Reference profiles bypass environment **settings** while
retaining descriptive environment **metadata** for reporting. Metadata
must never change simulation, measurement flow or deterministic hashes.
