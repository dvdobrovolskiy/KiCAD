# Building the modified full KiCad suite

Use KiCad's [platform build instructions](https://dev-docs.kicad.org/en/build/)
to install the compiler, CMake, Ninja and dependencies. The source checkout contains
the upstream vcpkg manifests and a `CMakePresets.json.sample` for Windows. Its sample
paths must be adjusted to your machine; do not copy another developer's build cache.

This fork requires `KICAD_IPC_API=ON`. Keep `KICAD_BUILD_QA_TESTS=ON` for the native
regression targets. Configure an install prefix from the outset: some KiCad install
destinations are cached as absolute paths, so `cmake --install --prefix` alone does
not reliably relocate an existing build.

For example, after configuring your platform toolchain and dependencies:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DKICAD_IPC_API=ON -DKICAD_BUILD_QA_TESTS=ON -DCMAKE_INSTALL_PREFIX="$PWD/install"
cmake --build build --config Release --parallel 4
cmake --install build --config Release
```

On Windows, use an x64 Visual Studio Developer PowerShell and pass the vcpkg
toolchain and SWIG path as described in the upstream Windows guide. The example
above assumes those are already configured; it is not a dependency bootstrapper.
The default build target builds the full suite. Building only `eeschema` does not.

The root [make-exe.ps1](../../make-exe.ps1) is a short entry point for an already
configured CMake build:

```powershell
./make-exe.ps1 -BuildDirectory build -Jobs 4
./make-exe.ps1 -BuildDirectory build -Jobs 4 -Install
```

## Windows runtime layout

Launch the installed `bin/kicad.exe` with matching internal DLLs (`kigal`,
`kicommon`, `kiapi`, editor modules), external dependency DLLs, resources,
Python/wx runtime, MSVC runtime and font configuration. A lone EXE from a build
subdirectory is not a runnable distribution. Native `cmake --install` may need
the platform packaging steps for external runtimes. The helper above does not
claim to produce a redistributable installer.

Symbol, footprint and 3D model libraries are separate assets. Configure their
paths or install the stock libraries. KiGAD is also separate: install its IPC
plugin and enable KiCad's IPC API preference. The companion's own MCP setting
controls whether it opens the local listener.

## Windows x64 installer

Use the full Release build above with SWIG PCB scripting and IPC enabled. Start
with a fresh install prefix. Copy the x64 vcpkg release DLLs from `bin` and the
contents of `tools/python3` into the prefix's `bin`. Include the redistributable
x64 MSVC CRT DLLs there. Supply KiCad 10's `etc/fonts` under the prefix. Check
that the installed `_pcbnew.dll`, `Lib/site-packages/_pcbnew.pyd` and `pcbnew.py`
under `bin` all come from the same modified build.

Install Inno Setup 6 and the .NET Framework 4 compiler. From the repository root
run the following with your prepared runtime and its matching vcpkg triplet.

```powershell
.\make_installer.bat -Runtime .\install -Dependencies .\build\vcpkg_installed\x64-windows
.\tools\kigad\windows\test-installer.ps1
```

The test needs a Windows profile without this fork installed. It installs in a
temporary folder, checks the PCB Python bridge, exports an ECC83 board and
schematic and uninstalls the test copy. The installer includes this sample.
Other examples remain in [demos](../../demos).

The first three numbers in `tools/kigad/windows/version.txt` match the native
CLI version. The fourth identifies the Windows distribution. Use `-Bump` to
increment it for a new build, or omit it to reproduce an existing version.
After testing, commit the version and matching sources, tag as `v<version>`
and publish `dist/KiCADSetup.exe` and `dist/SHA256SUMS.txt` with that tag.
GitHub provides a source archive for the same tag. Keep the companion KiGAD
plugin and personal configuration outside the runtime directory.

## Tests

The bridge's native regression cases are in `qa_eeschema`:

```powershell
./build/qa/tests/eeschema/qa_eeschema.exe --run_test=TransientSchematicPreservesLiveEditorState,MalformedTransientSchematicPreservesLiveEditorState --report_level=detailed
```

Configure matching runtime/library paths first, as for other KiCad build-tree
tests. See the platform guide and existing QA setup for font/resource paths.
These two tests cover detached-model lifetime behavior, not the entire IPC surface.

In a separate KiGAD checkout, the recorded tests were:

```powershell
python -m pytest tests/test_schematic_live.py tests/test_schematic_mcp.py tests/test_schematic_service.py -q
python tests/test_core.py
```

The companion's `tools/smoke_schematic_mcp.py` and
`tools/smoke_schematic_startup.py` are local integration harnesses. They currently
expect the prepared Windows workspace and test configuration; they are not generic
CI tests bundled in this KiCad fork. The recorded build used the vcpkg checkout
`66c0373dc7fca549e5803087b9487edfe3aca0a1`, SWIG 4.3.1, MSVC and Ninja.
