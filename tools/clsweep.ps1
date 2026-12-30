param(
    [string]$ClRoot = "E:\Luke\src\CL",
    [string]$Manifest = "",
    [string]$Cprime = "",
    [string]$OutputDirectory = "",
    [string]$Filter = "*",
    [string[]]$ExtraArguments = @(),
    [int]$FailureTail = 0
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Manifest) {
    $Manifest = Join-Path $ClRoot "builds\msbuild-cpc\Release\compile_inputs.json"
}
if (-not $Cprime) {
    $Cprime = Join-Path $repo "build\cprime.exe"
}
if (-not $OutputDirectory) {
    $OutputDirectory = Join-Path $repo "build\cl-sweep"
}

$entries = Get-Content $Manifest -Raw | ConvertFrom-Json
$cprimePath = (Resolve-Path $Cprime).Path
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null

$ok = 0
$fail = 0
$crash = 0
$selected = 0
$rows = @()

for ($index = 0; $index -lt $entries.Count; $index++) {
    $entry = $entries[$index]
    if ($entry.Source -notlike $Filter -and
        (Split-Path -Leaf $entry.Source) -notlike $Filter) {
        continue
    }
    $selected++

    $object = Join-Path $OutputDirectory ($entry.Label + ".obj")
    $arguments = @($entry.Flags)
    $arguments += $ExtraArguments
    $arguments += @("-c", $entry.Source, "-o", $object)

    Push-Location $entry.Directory
    try {
        $oldPreference = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        try {
        $text = @(& $cprimePath @arguments 2>&1 |
                      ForEach-Object { $_.ToString() })
            $code = $LASTEXITCODE
        } finally {
            $ErrorActionPreference = $oldPreference
        }
    } finally {
        Pop-Location
    }

    $diagnostic = @($text | Where-Object { $_ -match "^cprime: error" } |
                    Select-Object -First 1)
    $message = ""
    if ($diagnostic.Count -gt 0) {
        if ($diagnostic[0] -match "^cprime: error CPRIME[0-9]+: (.*): ([^:]+)$") {
            $message = $matches[2]
        } else {
            $message = $diagnostic[0]
        }
    } elseif ($code -ne 0) {
        $message = "crash/no diagnostic"
    }

    if ($code -eq 0) {
        $ok++
    } else {
        $fail++
        if ($code -eq -1073741819) {
            $crash++
        }
        $source = $entry.Source
        $detail = if ($diagnostic.Count -gt 0) { $diagnostic[0] } else { "" }
        Write-Output ("FAIL exit={0} {1}" -f $code, $source)
        if ($detail) {
            Write-Output ("  {0}" -f $detail)
        }
        if ($FailureTail -gt 0 -and $text.Count -gt 0) {
            $text | Select-Object -Last $FailureTail | ForEach-Object {
                Write-Output ("  trace: {0}" -f $_)
            }
        }
    }

    $rows += [pscustomobject]@{
        Status = if ($code -eq 0) { "OK" } else { "FAIL" }
        Code = $code
        Source = $entry.Source
        Message = $message
    }
}

Write-Output ("RESULT ok={0} fail={1} crash={2} selected={3}" -f
              $ok, $fail, $crash, $selected)
Write-Output "FIRST-DIAGNOSTIC GROUPS"
$rows |
    Where-Object Status -eq "FAIL" |
    Group-Object Message |
    Sort-Object Count -Descending |
    Select-Object Count, Name |
    Format-Table -AutoSize |
    Out-String -Width 240 |
    Write-Output

if ($fail -ne 0) {
    exit 1
}
