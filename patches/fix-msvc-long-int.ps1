param(
    [Parameter(Mandatory = $true)]
    [string]$SourceRoot
)

$ErrorActionPreference = "Stop"

$replacements = @(
    @{
        Path = Join-Path $SourceRoot "src/overlay.cpp"
        Before = "std::min(16384, rect.right - rect.left)"
        After = "std::min<LONG>(16384, rect.right - rect.left)"
    },
    @{
        Path = Join-Path $SourceRoot "src/overlay.cpp"
        Before = "std::min(16384, rect.bottom - rect.top)"
        After = "std::min<LONG>(16384, rect.bottom - rect.top)"
    },
    @{
        Path = Join-Path $SourceRoot "src/snow_engine.cpp"
        Before = "const int newWidth = std::max(0, localBounds.right - localBounds.left);"
        After = "const int newWidth = static_cast<int>(std::max<LONG>(0, localBounds.right - localBounds.left));"
    }
)

foreach ($item in $replacements) {
    if (-not (Test-Path -LiteralPath $item.Path)) {
        throw "Source file not found: $($item.Path)"
    }

    $source = [System.IO.File]::ReadAllText($item.Path)
    $matches = [regex]::Matches($source, [regex]::Escape($item.Before))

    if ($matches.Count -ne 1) {
        throw "Expected one occurrence of '$($item.Before)' in $($item.Path), found $($matches.Count)."
    }

    $source = $source.Replace($item.Before, $item.After)
    [System.IO.File]::WriteAllText(
        $item.Path,
        $source,
        [System.Text.UTF8Encoding]::new($false)
    )
}

$cmakePath = Join-Path $SourceRoot "CMakeLists.txt"
if (-not (Test-Path -LiteralPath $cmakePath)) {
    throw "CMakeLists.txt not found: $cmakePath"
}
$cmake = [System.IO.File]::ReadAllText($cmakePath)
$before = "target_link_options(Winterfall PRIVATE /OPT:REF /OPT:ICF)"
$after = "target_link_options(Winterfall PRIVATE /MANIFEST:NO /OPT:REF /OPT:ICF)"
$matches = [regex]::Matches($cmake, [regex]::Escape($before))
if ($matches.Count -ne 1) {
    throw "Expected one MSVC link-options declaration, found $($matches.Count)."
}
$cmake = $cmake.Replace($before, $after)
[System.IO.File]::WriteAllText($cmakePath, $cmake, [System.Text.UTF8Encoding]::new($false))

Write-Host "Applied 3 MSVC LONG/int fixes and disabled the duplicate generated manifest."
