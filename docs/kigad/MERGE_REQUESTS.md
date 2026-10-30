# Local draft descriptions

These are discussion/submission drafts, not posted merge requests. They describe
the implemented release-branch behavior and explicitly retain the work required
before a current-development submission.

## Proposal: Live schematic snapshots and atomic item edits over IPC

External schematic plugins currently need a way to inspect unsaved editor state
and apply a planned item batch without writing the open schematic file. This
prototype adds a displayed-sheet snapshot and a validated UUID-based edit command.
For example, a client reads a sheet, proposes resistor and label changes, and KiCad
applies the accepted batch as one native undo step. A manual edit made after the
snapshot rejects the batch instead of overwriting that newer state.

The implementation parses proposed content in a detached model, validates the
entire batch before staging changes, and uses `SCH_COMMIT`. Snapshot serialization
avoids updating live embedded-font data; transient parsing does not unregister
the editor's property listeners. Saving remains an explicit editor action.

Scope is the displayed, non-repeated sheet and supported item types. Hierarchy,
page metadata, shared-sheet instances and document-wide library changes are not
implemented. The native-format wire protocol is a prototype for discussion; it
must be reconciled with the development branch's typed schematic API.

Validation on the 10.0.7 Windows branch: full suite build; two native lifetime tests
(7 assertions); companion schematic/MCP tests; live add/update/remove, stale-edit
rejection, native undo/redo and saved-netlist checks during bridge validation.
No current-development or Linux/macOS validation is claimed. Additional native
handler tests and the development-branch port are pending.

Source series: `737e3d7648`, `15151c1135` (`topic/live-schematic-ipc`).

## Proposal: Opt-in startup actions for IPC plugins

An IPC plugin providing a local service currently has to be launched manually.
This prototype lets a plugin declare a `run-at-startup` action. Interactive KiCad
launches it after dependency setup, before a document is necessarily open. Ordinary
toolbar actions remain manual, and headless CLI runs do not start plugin services.

Startup actions run once per KiCad process, including across plugin rescans.
`KICAD_PARENT_PID` accompanies the existing IPC socket/token so an external service
can stop when its owner exits. The plugin owns cleanup, duplicate-instance handling
and any independent server authentication. There is no automatic crash restart.
Asynchronous action callbacks capture the action name by value to avoid retaining
a pointer invalidated by a plugin reload.

Validation on the 10.0.7 Windows branch: full build; real startup from the manager
without an open document and from the schematic editor; MCP edits without a chat
window; automatic listener shutdown after owner exit. Companion tests cover
duplicate launches, chat hiding/reopening and separate confirmation dialogs.

Discuss per-plugin user control, failed-launch retry semantics, environment
recreation, plugin removal and cross-platform lifetime behavior before accepting
the design. Native manager-level tests and current-development adaptation remain
pending. No complete Linux/macOS support claim is made for the KiGAD companion.

Independent source commit: `1d004184b7` (`topic/plugin-startup`). The combined
release branch carries the same feature as `26328ad37d`.
