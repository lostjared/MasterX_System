# Use the installed MasterX tools and MSYS2 UCRT64 in this PowerShell session.
param(
    [string] $UcrtBin = (Join-Path $env:SystemDrive 'msys64\ucrt64\bin')
)

$UcrtBin = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($UcrtBin).TrimEnd('\')
foreach ($tool in @("$PSScriptRoot\mxvmc.exe", "$UcrtBin\gcc.exe", "$UcrtBin\as.exe")) {
    if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) {
        throw "MasterX setup could not find $tool"
    }
}

# Keep both directories first without adding duplicates on subsequent calls.
$toolBins = @($PSScriptRoot, $UcrtBin)
$remaining = $env:Path -split ';' | Where-Object {
    $_.Trim().Trim('"').TrimEnd('\') -notin $toolBins
}
$env:Path = ($toolBins + $remaining) -join ';'
