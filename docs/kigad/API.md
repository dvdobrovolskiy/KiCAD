# Schematic IPC bridge and startup action contract

The extension uses KiCad's existing IPC transport, authentication token and
protobuf envelope. Its messages are defined in
`api/proto/schematic/schematic_commands.proto`, package `kiapi.schematic.types`.
Generate clients from this checkout; do not assume stock KiCad supports them.

## Live sheet reads and edits

1. `GetSheetSnapshot` accepts an optional absolute filename. Empty selects the
   displayed sheet; a nonempty name must match it.
2. `SheetSnapshot` contains filename, sheet instance path, project name and native
   schematic text. The text includes the editor's unsaved state.
3. `ApplySheetItems` supplies that exact filename/path/text, a proposed schematic,
   explicit `upsert_ids` and `remove_ids`, and an optional undo description.
4. KiCad rejects stale snapshots, changed sheet identity, repeated-sheet edits,
   busy tools, entered groups, outstanding API commits and invalid UUID batches.
   Proposed content is parsed in a detached model before live edits are staged.
5. Only listed items change. A successful batch is one native undo step; the
   response reports `changed_items`. The command never saves the document.

Supported items include symbols, lines, junctions, no-connects, labels, text,
text boxes, shapes and bus entries. Hierarchical-sheet creation/deletion, groups,
tables/images, page metadata, embedded-file changes and document-wide library
changes are outside this contract. Do not retry a mutation automatically after a
transport timeout; its outcome may be unknown. Read state again before deciding.

`RunAction` uses KiCad's existing action command/response types. It is guarded by
the editor busy state and outstanding IPC commits. Action identifiers are internal
KiCad details, not a stable replacement for dedicated API commands.

## Background startup

An example action in an IPC plugin's `plugin.json`:

```json
{
  "identifier": "start-background",
  "name": "Start background service",
  "description": "Run the plugin service without opening an assistant",
  "entrypoint": "background.py",
  "run-at-startup": true,
  "show-button": false,
  "scopes": []
}
```

`run-at-startup` defaults to false. Scope lists still govern toolbar/menu placement;
the startup action is process-wide and may run before an editor document exists.
The manager starts it only after dependencies are ready. Once-only state survives
plugin rescans in the same KiCad process. It does not implement crash restart or
restart a service when a manifest changes; restarting KiCad loads the new version.

Both Python and executable actions receive `KICAD_API_SOCKET`, `KICAD_API_TOKEN`,
and `KICAD_PARENT_PID`. The plugin must defer document access, avoid duplicate
services when its toolbar action is invoked, and stop when its owner exits.
The parent PID is a lifetime hint, not an authentication credential. Use the IPC
token for editor authentication and independent authentication for exposed servers.

The KiGAD companion implements these behaviors on Windows. This fork supplies no
resident MCP server by itself and does not launch plugin services from KiCad CLI.
