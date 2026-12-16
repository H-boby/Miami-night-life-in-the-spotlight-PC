<#
.SYNOPSIS
    Automated Windows 10/11 x64 Release Build & Packaging Script for Miami Nights PC Port.
.PARAMETER VcpkgRoot
    Path to vcpkg installation (default: C:\vcpkg).
#>
param(
    [string]$VcpkgRoot = "C:\vcpkg"
)

$ErrorActionPreference = "Stop"

Write-Host "=== 1. Ensuring SDL2 x64-windows via vcpkg ==="
& "$VcpkgRoot\vcpkg.exe" install sdl2:x64-windows
if ($LASTEXITCODE -ne 0) { throw "vcpkg SDL2 installation failed with exit code $LASTEXITCODE." }

Write-Host "=== 2. Configuring CMake (Visual Studio 2022 x64) ==="
cmake -B build_win64 -S . -G "Visual Studio 17 2022" -A x64 `
    -DCMAKE_TOOLCHAIN_FILE="$VcpkgRoot\scripts\buildsystems\vcpkg.cmake"
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed with exit code $LASTEXITCODE." }

Write-Host "=== 3. Building Release ==="
cmake --build build_win64 --config Release
if ($LASTEXITCODE -ne 0) { throw "Release build failed with exit code $LASTEXITCODE." }

Write-Host "=== 4. Running Core Tests ==="
ctest --test-dir build_win64 -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "CTest failed with exit code $LASTEXITCODE." }

Write-Host "=== 5. Packaging Portable Windows x64 Release ==="
$DistDir = "dist\MiamiNightsPC_win64"
if (Test-Path $DistDir) { Remove-Item -Recurse -Force $DistDir }
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

$GameExe = "build_win64\Release\MiamiNights.exe"
if (-not (Test-Path $GameExe)) {
    $GameExe = "build_win64\Release\MiamiNightsPC.exe"
}
if (-not (Test-Path $GameExe)) {
    throw "The game executable was not generated (expected MiamiNights.exe or MiamiNightsPC.exe in build_win64\Release)."
}
Copy-Item $GameExe "$DistDir\MiamiNights.exe"
if (Test-Path "build_win64\Release\SDL2.dll") {
    Copy-Item "build_win64\Release\SDL2.dll" "$DistDir\"
} elseif (Test-Path "$VcpkgRoot\installed\x64-windows\bin\SDL2.dll") {
    Copy-Item "$VcpkgRoot\installed\x64-windows\bin\SDL2.dll" "$DistDir\"
} else {
    throw "SDL2.dll not found in build_win64\Release or $VcpkgRoot\installed\x64-windows\bin"
}
Copy-Item -Recurse "assets" "$DistDir\assets"
Copy-Item "README.md" "$DistDir\"

Compress-Archive -Path "$DistDir\*" -DestinationPath "dist\MiamiNightsPC_win64_release.zip" -Force
Write-Host "Done! Release created at dist\MiamiNightsPC_win64_release.zip"
