param(
    [string]$Cprime = "",
    [string]$Filter = "*.cpp"
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Cprime) {
    $Cprime = Join-Path $repo "build\cprime.exe"
}
$cprimePath = (Resolve-Path $Cprime).Path
$tests = Get-ChildItem (Join-Path $repo "tests\cl") -Filter $Filter -File |
         Sort-Object Name
$objects = Join-Path $repo "build\cltests"
New-Item -ItemType Directory -Force -Path $objects | Out-Null

$ok = 0
$fail = 0
foreach ($test in $tests) {
    $oldPreference = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        $object = Join-Path $objects ($test.BaseName + ".obj")
        $text = @(& $cprimePath -c $test.FullName -o $object 2>&1 |
                  ForEach-Object { $_.ToString() })
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $oldPreference
    }
    if ($code -eq 0) {
        $ok++
    } else {
        $fail++
        Write-Output ("FAIL exit={0} {1}" -f $code, $test.Name)
        $text | ForEach-Object { Write-Output ("  {0}" -f $_) }
    }
}

Write-Output ("CL TESTS ok={0} fail={1} total={2}" -f $ok, $fail, $tests.Count)
if ($fail -ne 0) {
    exit 1
}
