param(
  [string]$Clang = "",
  [string]$LldLink = "",
  [string]$Kernel32Lib = "",
  [string]$Out = "build\cprime-clang.exe",
  [string]$Optimization = "-O2"
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$rootArg = if ($repo) { $repo } else { (Get-Location).Path }

if (-not $Clang) {
  $onPath = Get-Command clang.exe -ErrorAction SilentlyContinue
  if ($onPath) { $Clang = $onPath.Path }
}
if (-not $Clang -or -not (Test-Path -LiteralPath $Clang)) {
  throw "clang.exe was not found on PATH. Install LLVM/Clang or pass -Clang <path>."
}
$Clang = (Resolve-Path -LiteralPath $Clang).Path

if (-not $LldLink) {
  $candidate = Join-Path (Split-Path -Parent $Clang) "lld-link.exe"
  if (Test-Path -LiteralPath $candidate) { $LldLink = $candidate }
}
if (-not $LldLink) {
  $onPath = Get-Command lld-link.exe -ErrorAction SilentlyContinue
  if ($onPath) { $LldLink = $onPath.Path }
}
if (-not $LldLink -or -not (Test-Path -LiteralPath $LldLink)) {
  throw "lld-link.exe was not found beside Clang or on PATH. Pass -LldLink <path>."
}
$LldLink = (Resolve-Path -LiteralPath $LldLink).Path

if (-not $Kernel32Lib) {
  $kits = Join-Path ${env:ProgramFiles(x86)} "Windows Kits\10\Lib"
  if (Test-Path -LiteralPath $kits) {
    $found = Get-ChildItem -LiteralPath $kits -Directory |
      Sort-Object Name -Descending |
      ForEach-Object {
        Join-Path $_.FullName "um\x64\kernel32.lib"
      } |
      Where-Object { Test-Path -LiteralPath $_ } |
      Select-Object -First 1
    if ($found) { $Kernel32Lib = $found }
  }
}
if (-not $Kernel32Lib -or -not (Test-Path -LiteralPath $Kernel32Lib)) {
  throw "kernel32.lib was not found. Pass -Kernel32Lib <path>."
}
$Kernel32Lib = (Resolve-Path -LiteralPath $Kernel32Lib).Path

$outPath = if ([System.IO.Path]::IsPathRooted($Out)) {
  $Out
} else {
  Join-Path $rootArg $Out
}
$outDir = Split-Path -Parent $outPath
if ($outDir) { New-Item -ItemType Directory -Force -Path $outDir | Out-Null }
$objPath = [System.IO.Path]::ChangeExtension($outPath, ".obj")
$libObjPath = [System.IO.Path]::ChangeExtension($outPath, ".lib.obj")

Push-Location $rootArg
try {
  & $Clang -std=c99 -pedantic-errors $Optimization -fno-builtin -ffreestanding -fno-stack-protector `
    -nostdinc -I include -target x86_64-pc-windows-msvc -DCPRIME_CLANG_HOST=1 `
    -c src\cprime.c -o $objPath
  if ($LASTEXITCODE -ne 0) { throw "Clang compilation failed with exit $LASTEXITCODE." }

  & $Clang -std=c99 -pedantic-errors $Optimization -fno-builtin -ffreestanding -fno-stack-protector `
    -nostdinc -I include -target x86_64-pc-windows-msvc `
    -c src\cprime_lib.c -o $libObjPath
  if ($LASTEXITCODE -ne 0) { throw "Clang library compilation failed with exit $LASTEXITCODE." }

  & $LldLink /nologo /entry:_start /subsystem:console /nodefaultlib /machine:x64 `
    "/out:$outPath" $objPath $Kernel32Lib
  if ($LASTEXITCODE -ne 0) { throw "lld-link failed with exit $LASTEXITCODE." }
} finally {
  Pop-Location
}

$item = Get-Item -LiteralPath $outPath
Write-Output "wrote $($item.FullName) ($($item.Length) bytes)"
