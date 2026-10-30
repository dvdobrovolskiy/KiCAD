# Publication and upstream contribution plan

Prepared against official release `10.0.7`, commit
`69cafb907ebc09e7722a2a464b1d466fc2e3608d`. The official GitLab repository and
GitHub mirror report the same release tag and commit. This is genuine upstream
ancestry, not a new repository whose first commit is an imported source archive.

## Local branches

| Branch | Purpose | Relationship |
| --- | --- | --- |
| `feature/schematic-ipc-and-plugin-services` | Tested 10.0.7 fork plus publication documentation | Publish this as the fork's working branch |
| `topic/transient-schematic-models` | Detached models and read-only snapshot formatting | One commit on 10.0.7 |
| `topic/live-schematic-ipc` | Live sheet protocol, native batch edits and RunAction | Includes the transient-model prerequisite |
| `topic/plugin-startup` | Opt-in startup actions and owner PID | Independent one-commit branch on 10.0.7 |

Feature commits on the combined branch:

1. `737e3d7648` — isolate transient schematic models and read-only snapshots.
2. `15151c1135` — live schematic snapshot and atomic item-edit commands.
3. `26328ad37d` — opt-in plugin startup actions in interactive KiCad.

The independent startup branch contains equivalent changes in `1d004184b7`.
Publication documentation, the build/publish helpers, ignore entries and the
GitHub mirror-workflow guard are a separate commit. Keep those fork-specific
changes out of an upstream feature merge request.

## GitHub publication

The local remotes are `upstream` (official GitLab) and `github-mirror` (official
GitHub). `origin` will be created only when a personal GitHub fork is available.
The repository is a non-shallow partial clone; old blobs may download on demand,
but the complete ancestry of the release is present. A normal fork clone on
another machine does not require the original local source archive.

Run `tools/kigad/publish-github.ps1` to preview. With `-Publish`, it uses GitHub CLI
authentication to create or verify a personal fork, add `origin`, push the four
prepared branches without force, and select the combined branch as the fork's
default. It does not open an issue, PR, or merge request. Binary releases are a
separate task; no installer or dependency cache is pushed by this workflow.

The inherited GitHub PR-closing workflow is restricted to the official mirror so
it will not label or close contributions to this fork.

## Contributing to KiCad

KiCad's [contributor guide](../../CONTRIBUTING.md) asks contributors to discuss
larger features first and submit merge requests on GitLab. The
[official build/getting-started guide](https://dev-docs.kicad.org/en/build/getting-started/)
confirms that the GitHub repository is a mirror and GitHub PRs are not reviewed.
No external discussion or submission has been made as part of this preparation.

Use a personal GitLab fork of `kicad/code/kicad` when submitting upstream. The
same commits can be pushed there; a GitHub fork is not a prerequisite. Propose the
startup feature independently of the schematic bridge. The native API changes
are plugin-agnostic; do not include the KiGAD agent or its Windows service in a
KiCad merge request. [Draft descriptions](MERGE_REQUESTS.md) are prepared locally.

## Current development branch assessment

On 2026-10-31 the fetched development tip was
`b4f36da3cc098f4312689bdd6500d497f740932e` (2026-10-30). A non-mutating three-way
check using the 10.0.7 release as the explicit base found conflicts in:

- `common/api/api_plugin_manager.cpp`
- `common/pgm_base.cpp`
- `eeschema/api/api_handler_sch.cpp`
- `eeschema/api/api_handler_sch.h`
- `eeschema/schematic.cpp`
- `eeschema/schematic.h`
- `include/api/api_plugin_manager.h`

The newer schematic protocol uses `kiapi.schematic.commands` and already contains
hierarchy/netlist APIs. Even files that merge textually need semantic review;
the release's `kiapi.schematic.types` bridge cannot simply be copied over the
development protocol. The tested release branch has not been rebased or rebuilt
against that development tip. These are preparation results, not an upstream-ready
merge request or a prediction that maintainers will accept the protocol design.

Before submission:

1. Discuss the use cases, protocol shape and startup trust/lifetime model with
   maintainers; determine which functionality should use current typed APIs.
2. Create new submission branches from the then-current `upstream/master`. Port
   the relevant topic commits there, resolving both textual and semantic changes.
   Preserve the working 10.0.7 release branch.
3. Add handler-level malformed-input, UUID, busy-tool and transaction coverage;
   add native startup/reload/failure tests. The existing native tests cover only
   detached-model state; companion integration tests are not a substitute for CI.
4. Build and run the relevant native QA targets on the rebased branch. Validate
   Linux/macOS startup behavior and document any remaining platform restriction.
5. Follow the upstream formatting, UI and GitLab CI settings in CONTRIBUTING.md,
   then open separate draft merge requests with the tested commit IDs and results.

The existing Windows working build remains based on 10.0.7 throughout this process.
