# Build LudensScope-windows.exe from an existing build directory.
#
#   powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1 1.3.32
#
# Needs NSIS (makensis.exe) installed and a Release build in .\build .
param(
    [Parameter(Mandatory = $true)][string]$Version
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
Push-Location $root

try {
    if (-not (Test-Path "build\LudensScope_artefacts\Release\VST3\LudensScope.vst3")) {
        throw "no Release build in .\build - run cmake --build build --config Release first"
    }

    # Same trap as on macOS: the version in the exe comes from the CMake cache,
    # so a build directory left on an older release would ship the wrong number.
    # Read the cache rather than the exe metadata: JUCE writes its own version
    # resource, and a stale one there would fail the check for the wrong reason.
    $cacheLine = Select-String -Path "build\CMakeCache.txt" -Pattern "^LUDENSCOPE_VERSION:" |
                 Select-Object -First 1
    $builtVersion = if ($cacheLine) { ($cacheLine.Line -split "=")[-1] } else { "" }
    if ($builtVersion -ne $Version) {
        throw "artefact says version '$builtVersion' but this package is '$Version' - reconfigure with -DLUDENSCOPE_VERSION=$Version and rebuild"
    }

    # moduleinfo.json is written when the VST3 target is built, so it catches a
    # stale plug-in in a fresh package (a Standalone-only rebuild).
    $moduleInfo = "build\LudensScope_artefacts\Release\VST3\LudensScope.vst3\Contents\Resources\moduleinfo.json"
    if (-not (Test-Path $moduleInfo)) {
        throw "no VST3 moduleinfo.json - build the plug-in targets first"
    }
    # JUCE writes moduleinfo.json with trailing commas, which ConvertFrom-Json
    # refuses; the version is one plain field, so read it with a regex.
    $moduleVersion = ""
    $moduleMatch = Select-String -Path $moduleInfo -Pattern '"Version"\s*:\s*"([^"]+)"' |
                    Select-Object -First 1
    if ($moduleMatch) { $moduleVersion = $moduleMatch.Matches[0].Groups[1].Value }
    if ($moduleVersion -ne $Version) {
        throw "VST3 moduleinfo says version '$moduleVersion' but this package is '$Version' - build all targets"
    }

    $template = Get-Content (Join-Path $PSScriptRoot "package-windows.nsi") -Raw
    $script = $template.Replace("__VERSION__", $Version).Replace("__VERSION4__", "$Version.0")
    Set-Content -Path "LudensScope.nsi" -Value $script -Encoding UTF8

    # NSIS is not always installed into Program Files: the local Windows box
    # keeps it in C:\tools, and a portable copy is often on PATH.
    $candidates = @(
        "C:\Program Files (x86)\NSIS\makensis.exe",
        "C:\Program Files\NSIS\makensis.exe",
        "C:\tools\nsis\makensis.exe",
        "C:\tools\nsis\Bin\makensis.exe"
    )
    if ($env:NSIS_HOME) { $candidates = @(Join-Path $env:NSIS_HOME "makensis.exe") + $candidates }
    $makensis = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $makensis) {
        $makensis = (Get-Command makensis.exe -ErrorAction SilentlyContinue).Source
    }
    if (-not $makensis) { throw "makensis.exe not found - install NSIS or set NSIS_HOME" }
    "using $makensis"

    & $makensis "LudensScope.nsi"
    if (-not (Test-Path "LudensScope-windows.exe")) {
        throw "makensis finished without producing LudensScope-windows.exe"
    }

    Get-FileHash "LudensScope-windows.exe" -Algorithm SHA256 |
        Format-List Algorithm, Hash, Path
}
finally {
    Pop-Location
}
