param(
  [string]$CasesRoot = (Join-Path $PSScriptRoot '..\tests\compat\features'),
  [string]$Cprime = (Join-Path $PSScriptRoot '..\build\cprime.exe'),
  [int]$TimeoutMs = 5000,
  [string]$Filter = '*',
  [int]$MaxCases = 0
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$work = Join-Path $root 'build\cppcensus'
$report = Join-Path $root 'build\cppcensus.tsv'
if (-not (Test-Path -LiteralPath $CasesRoot)) {
  throw "Compatibility corpus is missing at '$CasesRoot'. See tests/compat/README.md."
}
$resolvedCases = (Resolve-Path $CasesRoot).Path
$resolvedCprime = (Resolve-Path $Cprime).Path

if (Test-Path -LiteralPath $work) {
  $resolvedWork = (Resolve-Path -LiteralPath $work).Path
  $buildRoot = (Resolve-Path (Join-Path $root 'build')).Path
  if (-not $resolvedWork.StartsWith($buildRoot, [StringComparison]::OrdinalIgnoreCase)) {
    throw "refusing to clean a census directory outside build: $resolvedWork"
  }
  Remove-Item -LiteralPath $resolvedWork -Recurse -Force
}
New-Item -ItemType Directory -Path $work -Force | Out-Null

function Read-Expectations([string]$path) {
  $result = @{
    Exit = 0
    Stdout = $null
    CompileOnly = $false
    CompileArgs = ''
    Sources = @()
  }
  foreach ($line in (Get-Content -LiteralPath $path -TotalCount 16)) {
    if ($line -match '^//\s*EXPECT_EXIT:\s*(-?\d+)') {
      $result.Exit = [int]$Matches[1]
    } elseif ($line -match '^//\s*EXPECT_STDOUT:\s?(.*)$') {
      $result.Stdout = $Matches[1]
    } elseif ($line -match '^//\s*EXPECT_COMPILE_ONLY:\s*1') {
      $result.CompileOnly = $true
    } elseif ($line -match '^//\s*EXPECT_COMPILE_ARGS:\s?(.*)$') {
      $result.CompileArgs = $Matches[1].Trim()
    } elseif ($line -match '^//\s*EXPECT_SOURCES:\s?(.*)$') {
      $result.Sources = @($Matches[1] | ConvertFrom-Json)
    }
  }
  return $result
}

function Invoke-Bounded([string]$file, [string[]]$arguments) {
  $start = [Diagnostics.ProcessStartInfo]::new()
  $start.FileName = $file
  $start.WorkingDirectory = $root
  $start.UseShellExecute = $false
  $start.CreateNoWindow = $true
  $start.RedirectStandardOutput = $true
  $start.RedirectStandardError = $true
  $start.Arguments = ($arguments | ForEach-Object {
    if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ }
  }) -join ' '
  $process = [Diagnostics.Process]::new()
  $process.StartInfo = $start
  [void]$process.Start()
  $outTask = $process.StandardOutput.ReadToEndAsync()
  $errTask = $process.StandardError.ReadToEndAsync()
  if (-not $process.WaitForExit($TimeoutMs)) {
    $process.Kill()
    $process.WaitForExit()
    return @{ Exit = 124; Stdout = ''; Stderr = 'timeout' }
  }
  $outText = $outTask.GetAwaiter().GetResult().Replace("`r`n", "`n").TrimEnd("`n")
  $errText = $errTask.GetAwaiter().GetResult().Trim()
  return @{ Exit = $process.ExitCode; Stdout = $outText; Stderr = $errText }
}

$rows = [Collections.Generic.List[string]]::new()
$rows.Add("status`tkind`tpath`tdetail")
$counts = @{
  compile = 0
  run = 0
  compile_only = 0
  platform_compile_only = 0
  multi_source = 0
  cxx20 = 0
  failed = 0
}

$cases = Get-ChildItem -LiteralPath $resolvedCases -Recurse -File |
  Where-Object {
    ($_.Extension -eq '.cpp' -or $_.Extension -eq '.c') -and
    $_.FullName -match '[\\/]pass[\\/]' -and $_.Name -like $Filter
  } | Sort-Object FullName
if ($MaxCases -gt 0 -and $cases.Count -gt $MaxCases) {
  $cases = $cases | Select-Object -First $MaxCases
}

$ordinal = 0
foreach ($case in $cases) {
  $ordinal++
  if (($ordinal % 100) -eq 0) {
    Write-Host "cppcensus: $ordinal/$($cases.Count)"
  }
  $expect = Read-Expectations $case.FullName
  if ($expect.CompileArgs -match '(^|\s)-fcoroutines(\s|$)') {
    $counts.cxx20++
    $rows.Add("skip`tcxx20`t$($case.FullName)`tC++20 coroutine row")
    continue
  }
  $platformLink = ($expect.CompileArgs -match '(^|\s)-l(?!kernel32\b)') -or
    ($case.Name -match 'psapi|shell|opengl|windows')
  $object = Join-Path $work ("case-{0}.obj" -f $ordinal)
  $exe = Join-Path $work ("case-{0}.exe" -f $ordinal)
  $compileArgs = @(
    '-c', '-I', $case.DirectoryName, '-o', $object, $case.FullName
  )
  $compiled = Invoke-Bounded $resolvedCprime $compileArgs
  if ($compiled.Exit -ne 0) {
    $counts.failed++
    $detail = ($compiled.Stderr -split "`r?`n" | Select-Object -First 1)
    $rows.Add("fail`tcompile`t$($case.FullName)`t$detail")
    continue
  }
  $counts.compile++

  if ($expect.CompileOnly -or $platformLink) {
    if ($platformLink) { $counts.platform_compile_only++ }
    else { $counts.compile_only++ }
    $kind = if ($platformLink) { 'platform-compile-only' } else { 'compile-only' }
    $rows.Add("pass`t$kind`t$($case.FullName)`t")
    continue
  }
  if ($expect.Sources.Count -ne 0) {
    $counts.multi_source++
    $rows.Add("skip`tmulti-source`t$($case.FullName)`tEXPECT_SOURCES requires object linking")
    continue
  }

  $linked = Invoke-Bounded $resolvedCprime @(
    '-I', $case.DirectoryName, '-o', $exe, $case.FullName
  )
  if ($linked.Exit -ne 0) {
    $counts.failed++
    $detail = ($linked.Stderr -split "`r?`n" | Select-Object -First 1)
    $rows.Add("fail`tlink`t$($case.FullName)`t$detail")
    continue
  }
  $ran = Invoke-Bounded $exe @()
  if ($ran.Exit -ne $expect.Exit) {
    $counts.failed++
    $rows.Add("fail`trun-exit`t$($case.FullName)`texpected=$($expect.Exit) actual=$($ran.Exit)")
    continue
  }
  if ($null -ne $expect.Stdout -and $ran.Stdout -ne $expect.Stdout) {
    $counts.failed++
    $rows.Add("fail`trun-stdout`t$($case.FullName)`texpected=[$($expect.Stdout)] actual=[$($ran.Stdout)]")
    continue
  }
  $counts.run++
  $rows.Add("pass`trun`t$($case.FullName)`t")
}

[IO.File]::WriteAllLines($report, $rows, [Text.UTF8Encoding]::new($false))
"cppcensus: cases=$($cases.Count) compile=$($counts.compile) run=$($counts.run) " +
  "compile-only=$($counts.compile_only) platform=$($counts.platform_compile_only) " +
  "multi-source=$($counts.multi_source) cxx20=$($counts.cxx20) failed=$($counts.failed)"
"report: $report"
if ($counts.failed -ne 0) { exit 1 }
