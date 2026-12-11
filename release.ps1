param(
    [string]$SDK = 'F:\MSFS\MSFS2024SDK',
    [switch]$Publish,
    [switch]$Draft
)
$ErrorActionPreference = 'Stop'
if ($Draft -and -not $Publish) { throw '-Draft requires -Publish.' }

$root = $PSScriptRoot
$package = 'alexdevid-fenix-pushback'
[xml]$definition = Get-Content -LiteralPath "$root\PackageDefinitions\$package.xml"
$version = [string]$definition.AssetPackage.Version
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "Invalid package version: $version" }
$tag = "v$version"

# Match the exact version heading, preserving subheadings in the release notes.
$changelog = Get-Content -LiteralPath "$root\CHANGELOG.md" -Raw
$pattern = '(?ms)^##[ \t]+(?:' + [regex]::Escape($tag) + ')[ \t]*\r?\n(?<notes>.*?)(?=^##[ \t]+|\z)'
$result = [regex]::Match($changelog, $pattern)
if (-not $result.Success -or -not $result.Groups['notes'].Value.Trim()) {
    throw "No release notes found for $tag in CHANGELOG.md"
}
$notes = $result.Groups['notes'].Value.Trim()

if ($Publish) {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) { throw 'Install GitHub CLI (gh) before publishing.' }
    & gh auth status
    if ($LASTEXITCODE) { throw 'GitHub CLI authentication failed.' }
    $status = & git -C $root status --porcelain
    if ($LASTEXITCODE -or $status) { throw 'Commit all changes before publishing.' }
    $commit = & git -C $root rev-parse HEAD
    if ($LASTEXITCODE) { throw 'Cannot resolve HEAD.' }
    & git -C $root fetch origin
    if ($LASTEXITCODE) { throw 'Cannot refresh origin.' }
    $existingTag = & git -C $root ls-remote --tags origin "refs/tags/$tag" "refs/tags/$tag^{}"
    if ($LASTEXITCODE) { throw 'Cannot check remote tag.' }
    if ($existingTag) {
        $tagCommit = (($existingTag | Select-Object -Last 1) -split "\s+")[0]
        if ($tagCommit -ne $commit) { throw "$tag already points to a different commit." }
    }
    $remoteBranches = & git -C $root branch -r --contains $commit
    if ($LASTEXITCODE -or -not ($remoteBranches -match 'origin/')) {
        throw 'Push the release commit to origin before publishing.'
    }
}

& "$root\build.ps1" -SDK $SDK
$folder = Join-Path $root "Packages\$package"
$manifest = Get-Content -LiteralPath "$folder\manifest.json" -Raw | ConvertFrom-Json
if ($manifest.package_version -ne $version) { throw 'Built manifest version does not match release version.' }
$layout = Get-Content -LiteralPath "$folder\layout.json" -Raw | ConvertFrom-Json
$entries = @('manifest.json', 'layout.json') + @($layout.content | ForEach-Object { $_.path })
$zip = Join-Path $root "fenix-pushback-$tag.zip"

# Archive only files listed in the package layout, not stale SDK output.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$temporaryZip = $zip + '.tmp'
if (Test-Path -LiteralPath $temporaryZip) { Remove-Item -LiteralPath $temporaryZip }
$archive = [IO.Compression.ZipFile]::Open($temporaryZip, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($entry in $entries) {
        $file = Join-Path $folder $entry
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing package file: $entry" }
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file, "$package/$entry") | Out-Null
    }
} finally { $archive.Dispose() }
Move-Item -LiteralPath $temporaryZip -Destination $zip -Force
Write-Host "Created $zip"
Write-Host "`nRelease notes:`n$notes"

if ($Publish) {
    $notesFile = Join-Path $root '_PackageInt\release-notes.md'
    Set-Content -LiteralPath $notesFile -Value $notes -Encoding utf8NoBOM
    $arguments = @('release', 'create', $tag, $zip, '--repo', 'alexdevid/fenix-pushback', '--target', $commit, '--title', $tag, '--notes-file', $notesFile)
    if ($Draft) { $arguments += '--draft' }
    & gh @arguments
    if ($LASTEXITCODE) { throw 'GitHub release creation failed.' }
}

