<# Preview by default. -Publish creates/verifies a personal GitHub fork and pushes prepared branches. #>
param(
    [switch]$Publish,
    [ValidatePattern('^[A-Za-z0-9_.-]+$')]
    [string]$ForkName = 'kicad-source-mirror'
)
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$branches = @('feature/schematic-ipc-and-plugin-services', 'topic/transient-schematic-models',
              'topic/live-schematic-ipc', 'topic/plugin-startup')
Push-Location $repo
try {
    foreach ($branch in $branches) {
        & git show-ref --verify --quiet "refs/heads/$branch"
        if ($LASTEXITCODE -ne 0) { throw "Missing prepared local branch: $branch" }
    }
    & git merge-base --is-ancestor '10.0.7' $branches[0]
    if ($LASTEXITCODE -ne 0) { throw 'The publication branch must retain the official 10.0.7 ancestry.' }
    $changes = & git status --porcelain
    if ($LASTEXITCODE -ne 0) { throw 'Unable to inspect the working tree.' }
    if ($changes) { throw 'Commit or preserve working-tree changes before publishing.' }
    Write-Host "Source: $repo"
    Write-Host "Fork: authenticated GitHub user's $ForkName (parent KiCad/kicad-source-mirror)"
    Write-Host "Branches: $($branches -join ', ')"
    & git log --oneline "10.0.7..$($branches[0])"
    if (-not $Publish) {
        Write-Host 'Preview only. No remote changes. Run again with -Publish to create the fork and push.'
        return
    }

    Get-Command gh -ErrorAction Stop | Out-Null
    $owner = & gh api --hostname github.com user --jq .login
    if ($LASTEXITCODE -ne 0 -or -not $owner) { throw 'Authenticate GitHub CLI first with gh auth login.' }
    $fork = "$($owner.Trim())/$ForkName"
    $url = "https://github.com/$fork.git"
    $remotes = & git remote
    if ($remotes -contains 'origin') {
        $existing = & git remote get-url origin
        if ($existing -ne $url) { throw "Origin points to $existing. Review it before publishing to $url." }
    }

    $metadata = & gh api --hostname github.com "repos/$fork" 2>$null
    if ($LASTEXITCODE -ne 0) {
        & gh repo fork https://github.com/KiCad/kicad-source-mirror --fork-name $ForkName --clone=false --remote=false
        if ($LASTEXITCODE -ne 0) { throw 'GitHub fork creation failed.' }
        $metadata = $null
        for ($attempt = 0; $attempt -lt 10; $attempt++) {
            $metadata = & gh api --hostname github.com "repos/$fork" 2>$null
            if ($LASTEXITCODE -eq 0) { break }
            Start-Sleep -Seconds 2
        }
        if ($LASTEXITCODE -ne 0) { throw 'The fork is not ready yet. Retry this script after GitHub finishes creating it.' }
    }
    $details = ($metadata -join "`n") | ConvertFrom-Json
    if (-not $details.fork -or $details.parent.full_name -ine 'KiCad/kicad-source-mirror') {
        throw "$fork is not a direct fork of KiCad/kicad-source-mirror. No commits were pushed."
    }
    if ($remotes -notcontains 'origin') {
        & git remote add origin $url
        if ($LASTEXITCODE -ne 0) { throw 'Could not add the fork remote.' }
    }
    $refspecs = @($branches | ForEach-Object { "refs/heads/${_}:refs/heads/${_}" })
    & git push --atomic --set-upstream origin @refspecs
    if ($LASTEXITCODE -ne 0) { throw 'Push failed. No force push was attempted.' }
    & gh repo edit "https://github.com/$fork" --default-branch $branches[0]
    if ($LASTEXITCODE -ne 0) { throw 'Branches were pushed, but the default branch could not be changed.' }
    Write-Host "Published: https://github.com/$fork"
    Write-Host 'No upstream PR or merge request was opened. See docs/kigad/UPSTREAM.md for that workflow.'
} finally {
    Pop-Location
}
