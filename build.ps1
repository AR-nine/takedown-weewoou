param(
    [string]$Upstream="$PSScriptRoot\..\xboxrecomp",
    [string]$Runtime="$PSScriptRoot\..\xboxrecomp-wiiu",
    [string]$Generated="$PSScriptRoot\..\game_recomp\gen",
    [string]$Output="$PSScriptRoot\..\build-td-port",
    [string]$Devkit="C:\devkitPro",
    [string]$LanHost="",
    [switch]$NoHle,
    [string]$Python="python",
    [ValidateRange(1,32)][int]$Jobs=8
)
$ErrorActionPreference='Stop'
if ($LanHost -and ([ipaddress]$LanHost).AddressFamily -ne 'InterNetwork') { throw 'Expected IPv4' }
$env:TD_UP=(Resolve-Path -LiteralPath $Upstream).Path
$env:TD_XR=(Resolve-Path -LiteralPath $Runtime).Path
$env:TD_GEN=(Resolve-Path -LiteralPath $Generated).Path
$env:TD_DKP=(Resolve-Path -LiteralPath $Devkit).Path
$env:TD_OUT=[IO.Path]::GetFullPath($Output)
[void][IO.Directory]::CreateDirectory($env:TD_OUT)
$env:TD_HLE=if ($NoHle) {'OFF'} else {'ON'}
$env:TD_HOST=$LanHost
$env:TD_JOBS="$Jobs"
if (!$NoHle) {
    if ($Python -eq "python" -and !(Get-Command python -ErrorAction SilentlyContinue)) {
        $Python=(Get-ChildItem "$env:LOCALAPPDATA\Programs\Python\Python3*\python.exe" |
            Sort-Object FullName -Descending | Select-Object -First 1).FullName
        if (!$Python) { throw "Pass -Python with the Python 3 executable path" }
    }
    & $Python "$PSScriptRoot/tools/specialize.py" $env:TD_GEN "$env:TD_OUT/native"
    if ($LASTEXITCODE) { throw 'HLE specialization failed' }
}
Push-Location $PSScriptRoot
try {
    & "$Devkit\msys2\usr\bin\bash.exe" -l ("$PSScriptRoot/tools/build.sh" -replace '\\','/')
    if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }
} finally { Pop-Location }
