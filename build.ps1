param([string]$SDK = 'F:\MSFS\MSFS2024SDK')
$ErrorActionPreference = 'Stop'
$w = "$SDK\WASM"
[xml]$definition = Get-Content "$PSScriptRoot\PackageDefinitions\alexdevid-fenix-pushback.xml"
$version = $definition.AssetPackage.Version
$output = Join-Path $PSScriptRoot 'Packages\alexdevid-fenix-pushback'
$modules = Join-Path $output 'modules'
New-Item -ItemType Directory -Force $modules | Out-Null
$obj = Join-Path $PSScriptRoot '_PackageInt\main.obj'
New-Item -ItemType Directory -Force (Split-Path $obj) | Out-Null
$staging = Join-Path $PSScriptRoot 'PackageSources\modules'
New-Item -ItemType Directory -Force $staging | Out-Null
$wasm = Join-Path $staging 'pushback.wasm'
$objects = @()
foreach ($source in (Get-ChildItem "$PSScriptRoot\PackageSources\WASM" -Recurse -File -Filter *.cpp)) {
    $obj = Join-Path $PSScriptRoot ("_PackageInt\" + $source.BaseName + ".obj")
    & "$w\llvm\bin\clang-cl.exe" /nologo /c /GS- /clang:-O2 /clang:-std=c++17 /Zc:__cplusplus '--target=wasm32-unknown-wasi' "/clang:--sysroot=$w\wasi-sysroot" /clang:-fvisibility=hidden /clang:-fno-stack-protector /clang:-ffunction-sections /clang:-fdata-sections /clang:-fstack-size-section /clang:-fms-extensions /clang:-mbulk-memory "/I$w\include" "/I$SDK\SimConnect SDK\include" "/Fo$obj" $source.FullName
    if ($LASTEXITCODE) { throw 'WASM compilation failed' }
    $objects += $obj
}
& "$w\llvm\bin\wasm-ld.exe" --no-entry --stack-guard-page --allow-undefined --export-dynamic --export-table --export malloc --export free --export __wasm_call_ctors --export mallinfo --export mchunkit_begin --export mchunkit_next --export get_pages_state --export mark_decommit_pages --export GetSimConnectVersion -L "$w\wasi-sysroot\lib\wasm32-wasi" $objects -lc++ -lc++abi -lc "$w\wasi-sysroot\lib\wasm32-wasi\libclang_rt.builtins-wasm32.a" "$w\WasmVersions\MSFS_WasmVersions.a" -o $wasm
if ($LASTEXITCODE) { throw 'WASM linking failed' }
Copy-Item -LiteralPath $wasm -Destination $modules -Force
$file = Get-Item $wasm
$thumbnail = Join-Path $output 'ContentInfo\alexdevid-fenix-pushback\thumbnail.jpg'
New-Item -ItemType Directory -Force (Split-Path $thumbnail) | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot\PackageDefinitions\alexdevid-fenix-pushback\ContentInfo\thumbnail.jpg" -Destination $thumbnail -Force
$image = Get-Item -LiteralPath $thumbnail
Copy-Item "$PSScriptRoot\PackageSources\HTML_UI\*" -Destination (New-Item -ItemType Directory -Force "$output\html_ui").FullName -Recurse -Force
$content = @(
    @{ path = 'modules/pushback.wasm'; size = $file.Length; date = $file.LastWriteTimeUtc.ToFileTimeUtc() }
    @{ path = 'ContentInfo/alexdevid-fenix-pushback/thumbnail.jpg'; size = $image.Length; date = $image.LastWriteTimeUtc.ToFileTimeUtc() }
)
foreach ($dir in @('html_ui')) {
    foreach ($asset in (Get-ChildItem "$output\$dir" -Recurse -File)) {
        $content += @{ path = $asset.FullName.Substring($output.Length + 1).Replace('\','/'); size = $asset.Length; date = $asset.LastWriteTimeUtc.ToFileTimeUtc() }
    }
}
@{ content = $content } | ConvertTo-Json -Depth 5 | Set-Content "$output\layout.json" -Encoding utf8NoBOM
@{ dependencies = @(); content_type = 'MISC'; title = 'Fenix Pushback'; manufacturer = ''; creator = 'alexdevid'; package_version = $version; minimum_game_version = '1.9.36'; export_type = 'Community'; total_package_size = [string](($content | Measure-Object -Property size -Sum).Sum); release_notes = @{ neutral = @{ LastUpdate = ''; OlderHistory = '' } } } | ConvertTo-Json -Depth 5 | Set-Content "$output\manifest.json" -Encoding utf8NoBOM
Write-Host "Built $output"
