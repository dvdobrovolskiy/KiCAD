# SPDX-License-Identifier: GPL-3.0-or-later
param([string]$Installer = "$PSScriptRoot/../../../dist/KiCADSetup.exe")
$ErrorActionPreference = 'Stop'
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{0897CCA5-1EFC-4D47-91CB-E3C9CFF13DE9}_is1'
if (Test-Path -LiteralPath $key) { throw 'Run this test in a profile without KiCad for KiGAD installed.' }
$work = Join-Path ([IO.Path]::GetTempPath()) ('KiCad-test-' + [guid]::NewGuid().ToString('N'))
$app = Join-Path $work 'Test install'
New-Item -ItemType Directory -Path $work | Out-Null
Write-Host "Test logs and exports in $work"
$flags = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOCLOSEAPPLICATIONS'
$proc = Start-Process -FilePath (Resolve-Path -LiteralPath $Installer).Path -WindowStyle Hidden -Wait -PassThru -ArgumentList "$flags /NOICONS /TASKS= /DIR=""$app"" /LOG=""$work\setup.log"""
if ($proc.ExitCode -ne 0) { throw "Setup failed with exit code $($proc.ExitCode)." }
$registered = (Get-ItemProperty -LiteralPath $key).InstallLocation
if ($registered.TrimEnd('\') -ne $app) { throw 'Unexpected installation directory.' }
$savedConfig = $env:KICAD_CONFIG_HOME
try {
    $env:KICAD_CONFIG_HOME = Join-Path $work 'config'
    $cli = "$app/bin/kicad-cli.exe"
    $version = [version](Get-Content -LiteralPath "$app/version.txt" -Raw).Trim()
    $actual = & $cli version
    if ($LASTEXITCODE -ne 0 -or $actual -ne $version.ToString(3)) { throw "Unexpected CLI version $actual." }
    foreach ($path in @('Launcher.exe','bin/kicad.exe','bin/pcbnew.exe','bin/eeschema.exe',
                         'licenses/LICENSE','licenses/vcpkg/wxwidgets-33.txt','etc/fonts/fonts.conf')) {
        if (!(Test-Path -LiteralPath "$app/$path")) { throw "Missing $path" }
    }
    & "$app/bin/python.exe" -I -B -c "import wx, pcbnew; p=pcbnew.GetBoardScreenPosition(0,0); assert (p.x,p.y)==(-2**31,-2**31); print(wx.version(), pcbnew.GetBuildVersion())"
    if ($LASTEXITCODE -ne 0) { throw 'PCB Python bridge failed.' }
    # Keep KiCad's newly generated project settings outside the install tree.
    Copy-Item -LiteralPath "$app/share/kicad/demos/ecc83" -Destination "$work/ecc83" -Recurse
    $demo = "$work/ecc83/ecc83-pp_v2"
    & $cli pcb export svg --mode-single --layers F.Cu,Edge.Cuts -o "$work/board.svg" "$demo.kicad_pcb"
    if ($LASTEXITCODE -ne 0 -or (Get-Item "$work/board.svg").Length -lt 1000) { throw 'Board export failed.' }
    & $cli sch export pdf -o "$work/sheet.pdf" "$demo.kicad_sch"
    if ($LASTEXITCODE -ne 0 -or (Get-Item "$work/sheet.pdf").Length -lt 1000) { throw 'Sheet export failed.' }
} finally {
    $env:KICAD_CONFIG_HOME = $savedConfig
    $proc = Start-Process -FilePath "$app/unins000.exe" -WindowStyle Hidden -Wait -PassThru -ArgumentList "$flags /LOG=""$work\uninstall.log"""
    if ($proc.ExitCode -ne 0 -or (Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $app)) {
        throw 'Test uninstall failed.'
    }
}
Write-Host "Installer $version passed install, PCB bridge, both exports and uninstall."
