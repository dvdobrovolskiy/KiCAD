# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [string]$Runtime = "$PSScriptRoot/../../../install",
    [string]$Dependencies = "$PSScriptRoot/../../../build/vcpkg_installed/x64-windows",
    [string]$Output = "$PSScriptRoot/../../../dist",
    [string]$ISCC = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
    [switch]$Bump
)
$ErrorActionPreference = 'Stop'
$runtimePath = (Resolve-Path -LiteralPath $Runtime).Path
$share = (Resolve-Path -LiteralPath "$Dependencies/share").Path
$compiler = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$versionFile = "$PSScriptRoot/version.txt"
$version = [version](Get-Content -LiteralPath $versionFile -Raw).Trim()
if ($version.Revision -lt 0) { throw 'Expected a four-part release version.' }
foreach ($file in @('bin/kicad.exe','bin/kicad-cli.exe','bin/eeschema.exe','bin/pcbnew.exe',
                    'bin/_pcbnew.dll','bin/_eeschema.dll','bin/python.exe','bin/vcruntime140.dll',
                    'bin/msvcp140.dll','bin/gerbview.exe','bin/pcb_calculator.exe','bin/pl_editor.exe',
                    'bin/bitmap2component.exe','etc/fonts/fonts.conf','share/kicad/resources/images.tar.gz')) {
    if (!(Test-Path -LiteralPath "$runtimePath/$file" -PathType Leaf)) { throw "Missing $file" }
}
$cliVersion = & "$runtimePath/bin/kicad-cli.exe" version
if ($LASTEXITCODE -ne 0 -or $cliVersion -ne $version.ToString(3)) {
    throw "KiCad CLI version '$cliVersion' does not match $version."
}
& "$runtimePath/bin/python.exe" -I -B -c "import pcbnew, wx; p=pcbnew.GetBoardScreenPosition(0,0); assert (p.x,p.y)==(-2**31,-2**31)"
if ($LASTEXITCODE -ne 0) { throw 'PCB projection or embedded Python check failed.' }

$outputPath = (New-Item -ItemType Directory -Force -Path $Output).FullName
$stage = Join-Path $outputPath ('stage-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path "$stage/licenses/vcpkg" -Force | Out-Null
$licenses = Get-ChildItem -LiteralPath $share -Filter copyright -File -Recurse
if (!$licenses) { throw 'Missing vcpkg dependency notices.' }
foreach ($license in $licenses) {
    $name = $license.Directory.Name
    Copy-Item -LiteralPath $license.FullName -Destination "$stage/licenses/vcpkg/$name.txt"
}
& $compiler /nologo /target:winexe /platform:x64 /reference:System.Windows.Forms.dll "/out:$stage\Launcher.exe" "$PSScriptRoot\Launcher.cs"
if ($LASTEXITCODE -ne 0) { throw 'Launcher compilation failed.' }
if ($Bump) {
    $version = [version]($version.ToString(3) + '.' + ($version.Revision + 1))
    Set-Content -LiteralPath $versionFile -Value $version.ToString() -Encoding ASCII
}
& $ISCC /Q "/DVersion=$version" "/DRuntime=$runtimePath" "/DStage=$stage" "/DOutput=$outputPath" "$PSScriptRoot\Installer.iss"
if ($LASTEXITCODE -ne 0) { throw 'Inno Setup compilation failed.' }
$installer = Get-Item -LiteralPath "$outputPath/KiCADSetup.exe"
if ($installer.VersionInfo.ProductVersion.Trim() -ne $version.ToString()) { throw 'Unexpected installer version.' }
$checksum = (Get-FileHash -LiteralPath $installer.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
"$checksum  KiCADSetup.exe" | Set-Content -LiteralPath "$outputPath/SHA256SUMS.txt" -Encoding ASCII
Write-Host "Built $($installer.FullName) v$version ($checksum)"
