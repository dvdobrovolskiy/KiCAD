# KiCad with live schematic IPC and plugin startup

Experimental full-suite KiCad fork based on the official **10.0.7** release,
commit [69cafb907e](https://gitlab.com/kicad/code/kicad/-/commit/69cafb907ebc09e7722a2a464b1d466fc2e3608d).
This distribution starts at that source snapshot and keeps the individual changes
above it. Full prior history is available in [KiGAD-host](https://github.com/dvdobrovolskiy/KiGAD-host/tree/feature/schematic-ipc-and-plugin-services).
This is an unofficial build.

The changes enable external schematic plugins to work on unsaved editor state and
allow a plugin to start a background service when interactive KiCad loads it.
KiGAD uses these facilities for its assistant and authenticated local MCP server.
The MCP server and AI-provider integrations belong to the separate KiGAD plugin;
they are not embedded in KiCad and are not required to build this fork.

## Changes

- `pcbnew.GetBoardScreenPosition(x, y)` converts board coordinates in KiCad
  internal units to desktop pixels on the GUI thread. If the editor or point
  is hidden, the function returns `(INT_MIN, INT_MIN)` as a `VECTOR2I`.
- `GetSheetSnapshot` reads the displayed schematic, including unsaved edits.
- `ApplySheetItems` validates a snapshot and explicit UUID batch, then applies one
  native `SCH_COMMIT`. Accepted changes can be undone normally and are not saved.
- Detached schematic parsing preserves the live editor's property listeners and
  lifetime state. Snapshot formatting does not update embedded fonts.
- The schematic IPC handler exposes `RunAction`, including native undo/redo.
- An action may opt into `run-at-startup: true`. KiCad launches it once after the
  plugin environment is ready and supplies `KICAD_PARENT_PID` with the IPC socket
  and token. Headless CLI processes do not load startup plugins.

See [the API contract](docs/kigad/API.md), [build instructions](docs/kigad/BUILD.md),
and [the upstream plan](docs/kigad/UPSTREAM.md).

## Scope and limitations

Live edits are restricted to the displayed, non-repeated sheet and supported item
types. Stale snapshots, active drawing tools, outstanding IPC commits, entered
groups and unsupported changes are rejected. This bridge does not create hierarchy,
edit page settings or shared-sheet instances, or provide live ERC or PCB sync.
The native-format protocol is tied to this source version; it is not a claim of
compatibility with KiCad's evolving development-branch schematic API.

Startup is opt-in in a plugin manifest and requires KiCad's IPC API preference.
The external plugin owns its UI, MCP enable setting and process cleanup. KiGAD's
Windows service watches the parent process, runs without a visible assistant,
and can show a separate edit-approval dialog. Other plugins must implement their
own lifetime handling; `KICAD_PARENT_PID` does not itself terminate a process.

## Validation recorded on Windows

- Full Release suite built with MSVC/Ninja, including manager, schematic and PCB
  editors, CLI and utilities; packaged CLI reported `10.0.7`.
- Two targeted native tests passed: `TransientSchematicPreservesLiveEditorState`
  and `MalformedTransientSchematicPreservesLiveEditorState` (7 assertions).
  The other 808 tests in that native test executable were not run in this check.
- Companion KiGAD: 29 schematic/MCP/service tests and 91 core checks passed.
- Disposable live checks exercised HTTP MCP read/add/remove against the packaged
  editor without changing the saved file. Native undo/redo and saved-netlist
  connectivity were checked during the original bridge validation.
- Native plugin startup was exercised from both the project manager (no sheet
  open) and the schematic editor. The background MCP listener shut down when its
  owning KiCad process exited. Companion tests cover duplicate launches,
  hidden/reopened chat and declined background approvals.

Linux/macOS, the full QA suite and rebased development-branch builds have not been
validated. Historical binaries were built before the recovered Git metadata and
publication documentation were added; their version string is not a new release tag.

## Publication and contribution

Windows distributions come from [KiCAD releases](https://github.com/dvdobrovolskiy/KiCAD/releases).
The following legacy helper is only for the separate upstream review fork.
It is not used to publish the installer.

```powershell
pwsh -File tools/kigad/publish-github.ps1
```

The script does not create a fork or push until invoked with `-Publish`. It then
uses your authenticated GitHub account, creates/verifies a fork of
`KiCad/kicad-source-mirror`, and pushes the prepared branches without force.
No binaries, dependency caches, user settings, keys or companion plugin files are
part of these commits. Native upstream licenses and notices are preserved; see
[LICENSE](LICENSE) and [LICENSE.README](LICENSE.README).

KiCad accepts upstream merge requests on **GitLab**, not its GitHub mirror. The
release branch is ready for publication, but upstream submission requires design
discussion and adaptation to current development. Nothing has been submitted to
upstream by preparing this repository.
