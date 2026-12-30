param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string] $InstallDir,

    [string] $VcpkgRoot = "C:\vcpkg",
    [string] $MxvkSource,
    [int] $Jobs = [Math]::Min([Environment]::ProcessorCount, 4),
    [switch] $Native
)

$ErrorActionPreference = "Stop"

function Invoke-Checked {
    param([Parameter(ValueFromRemainingArguments = $true)][string[]] $Command)

    & $Command[0] $Command[1..($Command.Length - 1)]
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code ${LASTEXITCODE}: $($Command -join ' ')"
    }
}

function ConvertTo-CMakePath {
    param([string] $Path)

    return ([System.IO.Path]::GetFullPath($Path) -replace "\\", "/")
}

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw "CMake was not found on PATH."
}
if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    throw "Ninja was not found on PATH."
}
if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
    throw "Run this script from an x64 Visual Studio Developer PowerShell so cl.exe is available."
}
if ($Jobs -lt 1) {
    throw "Jobs must be at least 1."
}

$ProjectDir = $PSScriptRoot
if (-not $MxvkSource) {
    $MxvkSource = Join-Path (Split-Path -Parent $ProjectDir) "MXVK"
}
$MxlexSource = Join-Path (Split-Path -Parent $ProjectDir) "MXLex"
$MxparserSource = Join-Path (Split-Path -Parent $ProjectDir) "MXParser"
$MxvmSource = Join-Path $ProjectDir "compiler/MXVM"
$DesktopSource = Join-Path $ProjectDir "system"
$AsteroidsSource = Join-Path $MxvmSource "src/frontend/pas/Asteroids"
$MutatrisSource = Join-Path $MxvmSource "examples/mxvk/mutatris"
$VcpkgToolchain = Join-Path $VcpkgRoot "scripts/buildsystems/vcpkg.cmake"
$VcpkgExe = Join-Path $VcpkgRoot "vcpkg.exe"
$VulkanBin = if ($env:VULKAN_SDK) { Join-Path $env:VULKAN_SDK "Bin" } else { $null }
$Glslc = if ($VulkanBin) { Join-Path $VulkanBin "glslc.exe" } else { $null }

foreach ($RequiredPath in @($MxvkSource, $VcpkgToolchain, $VcpkgExe, $Glslc)) {
    if (-not $RequiredPath -or -not (Test-Path -LiteralPath $RequiredPath)) {
        throw "Required build input is missing: $RequiredPath"
    }
}

$InstallDir = [System.IO.Path]::GetFullPath($InstallDir)
$BuildRoot = Join-Path $ProjectDir "build/windows-mxvm"
$SdkDir = Join-Path $BuildRoot "sdk"
$MxlexBuild = Join-Path $BuildRoot "mxlex"
$MxparserBuild = Join-Path $BuildRoot "mxparser"
$DesktopBuild = Join-Path $BuildRoot "desktop"
$AsteroidsBuild = Join-Path $BuildRoot "asteroids-assets"
$MutatrisBuild = Join-Path $BuildRoot "mutatris-assets"
$MxvmBuild = Join-Path $BuildRoot "mxvm"
$Toolchain = ConvertTo-CMakePath $VcpkgToolchain
$InstallPrefix = ConvertTo-CMakePath $InstallDir
$SdkPrefix = ConvertTo-CMakePath $SdkDir
$MxvkPath = ConvertTo-CMakePath $MxvkSource
$IconInclude = ConvertTo-CMakePath (Join-Path $ProjectDir "system/windows/ls-c-icon.cmake")
$env:VCPKG_ROOT = [System.IO.Path]::GetFullPath($VcpkgRoot)
$env:VULKAN_SDK = [System.IO.Path]::GetFullPath($env:VULKAN_SDK)
$PkgconfBin = Join-Path $VcpkgRoot "installed/x64-windows/tools/pkgconf"
$env:PATH = "$VulkanBin;$PkgconfBin;$env:PATH"

Write-Host "Installing required SDL packages through vcpkg..."
Invoke-Checked $VcpkgExe install `
    "sdl3:x64-windows" "sdl3-ttf:x64-windows" "libpng:x64-windows" `
    "libffi:x64-windows" "pcre2:x64-windows"

Write-Host "Building and installing MXLex..."
Invoke-Checked cmake -S $MxlexSource -B $MxlexBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_TOOLCHAIN_FILE=$Toolchain" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DCMAKE_INSTALL_PREFIX=$SdkPrefix" -DBUILD_TESTING=OFF
Invoke-Checked cmake --build $MxlexBuild --parallel $Jobs
Invoke-Checked cmake --install $MxlexBuild
Invoke-Checked cmake --install $MxlexBuild --prefix $InstallPrefix

Write-Host "Building and installing MXParser..."
Invoke-Checked cmake -S $MxparserSource -B $MxparserBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_TOOLCHAIN_FILE=$Toolchain" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DCMAKE_INSTALL_PREFIX=$SdkPrefix" `
    "-DMXLex_DIR=$SdkPrefix/lib/cmake/MXLex" `
    "-DMXVK_SOURCE_DIR=$MxvkPath" `
    "-DCMAKE_PROJECT_INCLUDE=$IconInclude" `
    -DBUILD_TESTING=OFF -DWITH_NATIVE_MODULES=ON `
    -DWITH_SDL3_DEMO=ON -DWITH_MXVK_DEMO=ON -DWITH_CUDA=OFF `
    -DCV=OFF -DWITH_EIGEN=OFF -DCMAKE_DISABLE_FIND_PACKAGE_CUDAToolkit=TRUE
Invoke-Checked cmake --build $MxparserBuild --parallel $Jobs
Invoke-Checked cmake --install $MxparserBuild
Invoke-Checked cmake --install $MxparserBuild --prefix $InstallPrefix

foreach ($Module in @("cstd.dll", "ls-graphics.dll", "ls-mxvk.dll")) {
    Invoke-Checked $VcpkgExe z-applocal `
        "--target-binary=$(Join-Path $SdkDir "bin/$Module")" `
        "--installed-bin-dir=$(Join-Path $VcpkgRoot "installed/x64-windows/bin")"
}

Write-Host "Building Asteroids assets..."
Invoke-Checked cmake -S $AsteroidsSource -B $AsteroidsBuild -G Ninja `
    "-DMXVK_SOURCE_DIR=$MxvkPath"
Invoke-Checked cmake --build $AsteroidsBuild --parallel $Jobs

Write-Host "Building Mutatris assets..."
Invoke-Checked cmake -S $MutatrisSource -B $MutatrisBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_TOOLCHAIN_FILE=$Toolchain" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DMXVK_SOURCE_DIR=$MxvkPath"
Invoke-Checked cmake --build $MutatrisBuild --parallel $Jobs

Write-Host "Building and installing MXVM..."
Invoke-Checked cmake -S $MxvmSource -B $MxvmBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DWITH_LSC=ON "-DCMAKE_PREFIX_PATH=$SdkPrefix" `
    "-DCMAKE_TOOLCHAIN_FILE=$Toolchain" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DCMAKE_INSTALL_PREFIX=$InstallPrefix" `
    -DWITH_SDL=ON -DWITH_MXVK=ON -DWITH_MUTATRIS=ON "-DWITH_ASTEROIDS=$(-not $Native)" `
    "-DMXVM_MUTATRIS_ASSET_DIR=$(ConvertTo-CMakePath $MutatrisBuild)" `
    "-DMXVM_ASTEROIDS_ASSET_DIR=$(ConvertTo-CMakePath $AsteroidsBuild)" `
    -DBUILD_TESTING=OFF
Invoke-Checked cmake --build $MxvmBuild --parallel $Jobs
Invoke-Checked cmake --install $MxvmBuild --prefix $InstallPrefix

$InitMx = Join-Path $InstallDir "bin/init-mx.ps1"
if (-not (Test-Path -LiteralPath $InitMx -PathType Leaf)) {
    throw "Installed PowerShell helper is missing: $InitMx"
}

$StringModuleDir = Join-Path $InstallDir "lib/modules/string"
$StringManifest = Join-Path $StringModuleDir "string.mxvm"
$StringIncludeManifest = Join-Path $InstallDir "include/mxvm/modules/string/string.mxvm"
$StringRuntime = Join-Path $StringModuleDir "mxvm_string.dll"
foreach ($Manifest in @($StringManifest, $StringIncludeManifest)) {
    if (-not (Test-Path -LiteralPath $Manifest)) {
        throw "Installed string module manifest is missing: $Manifest"
    }
    if (-not (Select-String -LiteralPath $Manifest -Pattern '^\s*extern\s+realtostr\s*$' -Quiet)) {
        throw "Installed string module manifest does not declare realtostr: $Manifest"
    }
}
if (-not (Test-Path -LiteralPath $StringRuntime)) {
    throw "Installed string module runtime is missing: $StringRuntime"
}
$RuntimeExports = & dumpbin /nologo /exports $StringRuntime
if ($LASTEXITCODE -ne 0 -or -not (($RuntimeExports -join "`n") -match '\bmxvm_string_realtostr\b')) {
    throw "Installed string module runtime does not export mxvm_string_realtostr: $StringRuntime"
}
Write-Host "Verified installed realtostr support in $StringModuleDir"

Write-Host "Building and installing the MasterX desktop..."
Invoke-Checked cmake -S $DesktopSource -B $DesktopBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_TOOLCHAIN_FILE=$Toolchain" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DCMAKE_INSTALL_PREFIX=$InstallPrefix" `
    -DMASTERX_USE_SDL2=OFF -DMASTERX_LSC=ON -DWITH_MXCMD=ON `
    "-DMASTERX_NATIVE_GAMES=$($Native.IsPresent)" `
    "-DMASTERX_ASTEROIDS_ASSET_DIR=$(ConvertTo-CMakePath $AsteroidsBuild)" `
    "-DMASTERX_MUTATRIS_RESOURCE_DIR=$(ConvertTo-CMakePath $MutatrisBuild)" `
    "-DMASTERX_MXPARSER_ROOT=$SdkPrefix" `
    "-DMASTERX_LSC_EXECUTABLE=$(ConvertTo-CMakePath (Join-Path $SdkDir 'bin/ls-c.exe'))" `
    "-DMASTERX_MXX_EXECUTABLE=$(ConvertTo-CMakePath (Join-Path $InstallDir 'bin/mxx.exe'))" `
    "-DMASTERX_MXVMC_EXECUTABLE=$(ConvertTo-CMakePath (Join-Path $InstallDir 'bin/mxvmc.exe'))" `
    "-DMASTERX_LSC2MXVM_EXECUTABLE=$InstallPrefix/bin/lsc2mxvm.exe" `
    -DMASTERX_BUILD_POOL=ON "-DMASTERX_POOL_DEMO_DIR=$MxvkPath/examples/pool_demo" `
    -DMASTERX_BUILD_MUTATRIS3D=ON `
    "-DMASTERX_LSC_EXAMPLES_DIR=$(ConvertTo-CMakePath (Join-Path $MxparserSource 'examples'))"
Invoke-Checked cmake --build $DesktopBuild --parallel $Jobs
Invoke-Checked cmake --install $DesktopBuild --prefix $InstallPrefix

Write-Host "Installed MasterX, MXCMD, MXLex, MXParser, MXVM, Asteroids, Mutatris, Mutatris 3D and 3D Pool to $InstallDir"
Write-Host "For an MSYS2 UCRT64 session, run & '$InitMx' in PowerShell."
