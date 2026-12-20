# Packages a clean, asset-free Windows x64 Release ZIP for Space Hulk: VOTBA Recomp (Enhanced).
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_release.ps1 [-Version v3.3.0-enhanced] [-SkipBuild] [-ScanVT]
param(
    [string]$Version = "v3.3.0-enhanced",
    [switch]$SkipBuild,
    [switch]$ScanVT,
    [string]$ExePath = "",
    [string]$EditorExePath = "",
    [string]$SdlPath = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
Push-Location $RepoRoot
try {
    if (-not $SkipBuild) {
        powershell -ExecutionPolicy Bypass -File tools\build.ps1
        if ($LASTEXITCODE -ne 0) { throw "Build failed (exit $LASTEXITCODE)" }
    }

    $exeSrc = if ($ExePath) { (Resolve-Path $ExePath).Path } else { Join-Path $RepoRoot "build\x64\hulk_enhanced_x64.exe" }
    $edSrc  = if ($EditorExePath) { (Resolve-Path $EditorExePath).Path } else { Join-Path $RepoRoot "build\x64\hulk_editor_x64.exe" }
    $sdlSrc = if ($SdlPath) { (Resolve-Path $SdlPath).Path } else { Join-Path $RepoRoot "build\x64\SDL2.dll" }
    if (-not (Test-Path $exeSrc)) { throw "Missing $exeSrc" }
    if (-not (Test-Path $edSrc))  { throw "Missing $edSrc" }
    if (-not (Test-Path $sdlSrc)) { throw "Missing $sdlSrc" }

    # 1. Verify DLL imports (no unexpected MSYS2/MinGW runtime DLLs) on both binaries
    foreach ($bin in @($exeSrc, $edSrc)) {
        Write-Host "[pkg] Checking PE imports of $(Split-Path -Leaf $bin)..."
        $dllLines = & C:\msys64\ucrt64\bin\objdump.exe -p $bin | Select-String "DLL Name:"
        foreach ($line in $dllLines) {
            $dll = ($line.Line -replace '.*DLL Name:\s*', '').Trim()
            if ($dll -match 'libgcc|libstdc|libwinpthread|msys-') {
                throw "Unexpected MinGW/MSYS2 runtime dependency in $(Split-Path -Leaf $bin): $dll"
            }
        }
        Write-Host "[pkg] DLL imports OK ($($dllLines.Count) entries, only SDL2.dll bundled)"
    }

    # 2. Stage spotless release directory (zero game assets, zero user configs/logs)
    $distDir = Join-Path $RepoRoot "dist"
    $stageName = "space-hulk-votba-recomp-$Version-win64"
    $stageDir = Join-Path $distDir $stageName
    $zipPath = Join-Path $distDir "$stageName.zip"

    if (Test-Path $stageDir) { Remove-Item -Recurse -Force $stageDir }
    if (Test-Path $zipPath)  { Remove-Item -Force $zipPath }
    New-Item -ItemType Directory -Force -Path $stageDir | Out-Null

    Copy-Item $exeSrc (Join-Path $stageDir "hulk_enhanced_x64.exe")
    Copy-Item $edSrc  (Join-Path $stageDir "hulk_editor_x64.exe")
    Copy-Item $sdlSrc (Join-Path $stageDir "SDL2.dll")
    Copy-Item (Join-Path $RepoRoot "README.md") (Join-Path $stageDir "README.md")
    Copy-Item (Join-Path $RepoRoot "LICENSE") (Join-Path $stageDir "LICENSE")
    Copy-Item (Join-Path $RepoRoot "THIRD_PARTY_NOTICES.md") (Join-Path $stageDir "THIRD_PARTY_NOTICES.md")
    Copy-Item (Join-Path $RepoRoot "recomplauncher.json") (Join-Path $stageDir "recomplauncher.json")
    $stageTools = Join-Path $stageDir "tools"
    New-Item -ItemType Directory -Force -Path $stageTools | Out-Null
    Copy-Item (Join-Path $RepoRoot "tools\import_crossport.py") (Join-Path $stageTools "import_crossport.py")
    Copy-Item (Join-Path $RepoRoot "tools\launch_local_mp.ps1") (Join-Path $stageTools "launch_local_mp.ps1")

    # Strip debug symbols from staged MinGW release binaries only (never run GNU strip on an MSVC PE)
    if (-not $ExePath) {
        & C:\msys64\ucrt64\bin\strip.exe --strip-unneeded (Join-Path $stageDir "hulk_enhanced_x64.exe")
        if ($LASTEXITCODE -ne 0) { throw "strip failed on hulk_enhanced_x64.exe" }
    }
    if (-not $EditorExePath) {
        & C:\msys64\ucrt64\bin\strip.exe --strip-unneeded (Join-Path $stageDir "hulk_editor_x64.exe")
        if ($LASTEXITCODE -ne 0) { throw "strip failed on hulk_editor_x64.exe" }
    }

    # 3. Clean-PATH smoke test from staged folder (verifies zero missing DLLs under Explorer PATH)
    $dataRoot = Join-Path $RepoRoot "data"
    if (Test-Path (Join-Path $dataRoot "HULKDATA\BIN\HULKW95.EXE")) {
        Write-Host "[pkg] Running bare-PATH smoke test from staged directory..."
        $scratchDir = Join-Path $distDir "_smoke_scratch"
        if (Test-Path $scratchDir) { Remove-Item -Recurse -Force $scratchDir }
        New-Item -ItemType Directory -Force -Path $scratchDir | Out-Null
        $oldPath = $env:PATH
        try {
            $env:PATH = "C:\Windows\System32;C:\Windows"
            & (Join-Path $stageDir "hulk_enhanced_x64.exe") --authentic --windowed 2 --root $dataRoot --mission TUT1 --deterministic --fast --exit-after 30 --config (Join-Path $scratchDir "hulk_enhanced.ini") --log (Join-Path $scratchDir "smoke_auth.log")
            if ($LASTEXITCODE -ne 0) { throw "Staged bare-PATH Authentic smoke test failed (exit $LASTEXITCODE)" }
            & (Join-Path $stageDir "hulk_enhanced_x64.exe") --enhanced --windowed 2 --root $dataRoot --mission TUT1 --exit-after 30 --config (Join-Path $scratchDir "hulk_enhanced.ini") --log (Join-Path $scratchDir "smoke_enh.log")
            if ($LASTEXITCODE -ne 0) { throw "Staged bare-PATH Enhanced smoke test failed (exit $LASTEXITCODE)" }
            & (Join-Path $stageDir "hulk_editor_x64.exe") --selftest-random 10 (Join-Path $scratchDir "rand_out")
            if ($LASTEXITCODE -ne 0) { throw "Staged bare-PATH Editor smoke test failed (exit $LASTEXITCODE)" }
        } finally {
            $env:PATH = $oldPath
        }
        # Clean any runtime-generated user/ directory created in stageDir during smoke test
        $stageUser = Join-Path $stageDir "user"
        if (Test-Path $stageUser) { Remove-Item -Recurse -Force $stageUser }
        Remove-Item -Recurse -Force $scratchDir
        Write-Host "[pkg] Bare-PATH smoke test PASS (Authentic + Enhanced)"
    }

    # 4. Asset-cleanliness audit on staged directory
    $allowedFiles = @("hulk_enhanced_x64.exe", "hulk_editor_x64.exe", "SDL2.dll", "README.md", "LICENSE", "THIRD_PARTY_NOTICES.md", "recomplauncher.json", "import_crossport.py", "launch_local_mp.ps1")
    $allowedDirs  = @("tools")
    $stagedFiles = Get-ChildItem -Recurse $stageDir
    foreach ($f in $stagedFiles) {
        if ($f.PSIsContainer) {
            if ($allowedDirs -notcontains $f.Name) {
                throw "Unexpected folder in staged release: $($f.FullName)"
            }
        } elseif ($allowedFiles -notcontains $f.Name) {
            throw "Unexpected file in staged release: $($f.FullName)"
        }
    }

    # 5. Create ZIP and compute SHA-256
    Compress-Archive -Path (Join-Path $stageDir "*") -DestinationPath $zipPath -CompressionLevel Optimal
    $hash = (Get-FileHash -Algorithm SHA256 $zipPath).Hash.ToLowerInvariant()
    $sizeKb = [math]::Round((Get-Item $zipPath).Length / 1024, 1)
    Write-Host "[pkg] Created $zipPath ($sizeKb KB)"
    Write-Host "[pkg] SHA-256: $hash"
    Write-Host "[pkg] VirusTotal URL: https://www.virustotal.com/gui/file/$hash"

    if ($ScanVT) {
        $vtScript = Join-Path $RepoRoot "tools\vt_scan.py"
        if (-not (Test-Path $vtScript)) { throw "Missing $vtScript" }
        Write-Host "[pkg] Running VirusTotal v3 scan..."
        python $vtScript $zipPath
        if ($LASTEXITCODE -ne 0) { throw "VirusTotal scan failed or flagged the archive (exit $LASTEXITCODE)" }
    }
} finally {
    Pop-Location
}
