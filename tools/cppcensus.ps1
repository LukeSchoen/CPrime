param(
  [string]$CasesRoot = (Join-Path $PSScriptRoot '..\tests\compat\features'),
  [string]$Cprime = (Join-Path $PSScriptRoot '..\build\cprime.exe'),
  [int]$TimeoutMs = 5000,
  [string]$Filter = '*',
  [int]$MaxCases = 0,
  [switch]$ExplicitExpectations,
  [ValidateSet('compile', 'link', 'run')]
  [string]$Mode = 'run'
)

$ErrorActionPreference = 'Stop'
if ($Filter -eq '*' -and -not $ExplicitExpectations) {
  throw "The unfiltered compatibility census is quarantined in the pedantic tier and banned from routine execution. Pass -Filter <pattern>; use -ExplicitExpectations for the bounded EXPECT_EXIT/EXPECT_STDOUT lane."
}
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$work = Join-Path $root 'build\cppcensus'
$report = Join-Path $root 'build\cppcensus.tsv'
if (-not (Test-Path -LiteralPath $CasesRoot)) {
  throw "Compatibility corpus is missing at '$CasesRoot'. See tests/compat/README.md."
}
$resolvedCases = (Resolve-Path $CasesRoot).Path
$resolvedCprime = (Resolve-Path $Cprime).Path

if ($Filter -eq '*' -and (Test-Path -LiteralPath $work)) {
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
  $lineCount = 0
  foreach ($line in [IO.File]::ReadLines($path)) {
    if ($lineCount++ -ge 16) { break }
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

function Resolve-TestSource([string]$source, [string]$caseDir, [string]$casesRoot) {
  $legacyRoot = 'tasks/C++17Compatibility/tests/features/'
  $normalized = $source -replace '\\', '/'
  if ($normalized.StartsWith($legacyRoot, [StringComparison]::OrdinalIgnoreCase)) {
    return [IO.Path]::GetFullPath((Join-Path $casesRoot $normalized.Substring($legacyRoot.Length)))
  }
  if (-not [IO.Path]::IsPathRooted($source)) {
    return [IO.Path]::GetFullPath((Join-Path $caseDir $source))
  }
  return [IO.Path]::GetFullPath($source)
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
  try {
    [void]$process.Start()
  } catch {
    return @{ Exit = 126; Stdout = ''; Stderr = $_.Exception.Message }
  }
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
$rows.Add("status`tkind`tpath`tdetail`tclassification")
$counts = @{
  compile = 0
  run = 0
  link = 0
  compile_only = 0
  platform_compile_only = 0
  multi_source = 0
  provider = 0
  cxx20 = 0
  failed = 0
}

$allCases = Get-ChildItem -LiteralPath $resolvedCases -Recurse -File |
  Where-Object {
    ($_.Extension -eq '.cpp' -or $_.Extension -eq '.c') -and
    $_.FullName -match '[\\/]pass[\\/]'
  } | Sort-Object FullName
$caseExpectations = @{}
foreach ($case in $allCases) {
  $caseExpectations[$case.FullName] = Read-Expectations $case.FullName
}
$cases = $allCases | Where-Object {
  if ($_.Name -notlike $Filter) { return $false }
  if (-not $ExplicitExpectations) { return $true }
  $expect = $caseExpectations[$_.FullName]
  return $expect.Exit -ne 0 -or $null -ne $expect.Stdout
}
if ($MaxCases -gt 0 -and $cases.Count -gt $MaxCases) {
  $cases = $cases | Select-Object -First $MaxCases
}

$providerPaths = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$companions = @{}
foreach ($case in $allCases) {
  $expect = $caseExpectations[$case.FullName]
  foreach ($source in $expect.Sources) {
    [void]$providerPaths.Add((Resolve-TestSource ([string]$source) $case.DirectoryName $resolvedCases))
  }
  foreach ($token in ($expect.CompileArgs -split '\s+' | Where-Object { $_ })) {
    if ($token -notmatch '^-' -and $token -match '\.(c|cpp)$') {
      [void]$providerPaths.Add((Resolve-TestSource $token $case.DirectoryName $resolvedCases))
    }
  }
  # A pass file can be a support implementation included by another pass row
  # rather than a standalone test.  It is still compiled in the compile column,
  # but its own row is not a standalone program for the link column.
  $lineCount = 0
  foreach ($line in [IO.File]::ReadLines($case.FullName)) {
    if ($lineCount++ -ge 64) { break }
    if ($line -match '^\s*#\s*include\s*"([^"]+\.(?:c|cpp))"') {
      $includePath = Resolve-TestSource $Matches[1] $case.DirectoryName $resolvedCases
      if (Test-Path -LiteralPath $includePath) {
        [void]$providerPaths.Add($includePath)
      }
    }
  }
  # The legacy dynamic-cast pair predates EXPECT_SOURCES metadata.  Its
  # `_main` translation unit owns the complete-program link with `_other`.
  if ($case.BaseName -match '_main$') {
    $baseOther = $case.BaseName -replace '_main$', '_other'
    $other = Join-Path $case.DirectoryName ($baseOther + $case.Extension)
    $other = [IO.Path]::GetFullPath($other)
    if (Test-Path -LiteralPath $other) {
      $companions[$case.FullName] = @($other)
      [void]$providerPaths.Add($other)
    }
  }
}

$ordinal = 0
foreach ($case in $cases) {
  $ordinal++
  if (($ordinal % 100) -eq 0) {
    Write-Host "cppcensus: $ordinal/$($cases.Count)"
  }
  $expect = $caseExpectations[$case.FullName]
  if ($expect.CompileArgs -match '(^|\s)-fcoroutines(\s|$)') {
    $counts.cxx20++
    $rows.Add("skip`tcxx20`t$($case.FullName)`tC++20 coroutine row`tcxx20")
    continue
  }
  $platformLink = ($expect.CompileArgs -match '(^|\s)-l(?!kernel32\b)') -or
    ($case.Name -match 'psapi|shell|opengl|windows')
  $extraCompileArgs = @()
  $extraSources = [Collections.Generic.List[string]]::new()
  if ($expect.CompileArgs) {
    foreach ($token in ($expect.CompileArgs -split '\s+' | Where-Object { $_ })) {
      if ($token -notmatch '^-' -and $token -match '\.(c|cpp)$') {
        $extraSources.Add((Resolve-TestSource $token $case.DirectoryName $resolvedCases))
      } else {
        $extraCompileArgs += $token
      }
    }
  }
  $sources = [Collections.Generic.List[string]]::new()
  $sources.Add($case.FullName)
  if ($expect.Sources.Count -ne 0) {
    foreach ($source in $expect.Sources) {
      $sourcePath = Resolve-TestSource ([string]$source) $case.DirectoryName $resolvedCases
      if (-not [StringComparer]::OrdinalIgnoreCase.Equals($sourcePath, $case.FullName)) {
        $sources.Add($sourcePath)
      }
    }
  }
  if ($companions.ContainsKey($case.FullName)) {
    foreach ($source in $companions[$case.FullName]) {
      if (-not [StringComparer]::OrdinalIgnoreCase.Equals($source, $case.FullName)) {
        $sources.Add($source)
      }
    }
  }
  foreach ($sourcePath in $extraSources) {
    if (-not [StringComparer]::OrdinalIgnoreCase.Equals($sourcePath, $case.FullName)) {
      $sources.Add($sourcePath)
    }
  }
  $isMultiSource = ($expect.Sources.Count -ne 0) -or
    ($extraSources.Count -ne 0) -or $companions.ContainsKey($case.FullName)

  $objects = [Collections.Generic.List[string]]::new()
  $sourceOrdinal = 0
  $allCompiled = $true
  foreach ($source in $sources) {
    $sourceOrdinal++
    $object = Join-Path $work ("case-{0}-source-{1}.obj" -f $ordinal, $sourceOrdinal)
    $compileArgs = @('-c', '-I', ($source | Split-Path -Parent), '-o', $object) +
      $extraCompileArgs + @($source)
    $compiled = Invoke-Bounded $resolvedCprime $compileArgs
    if ($compiled.Exit -ne 0) {
      $allCompiled = $false
      $counts.failed++
      $detail = ($compiled.Stderr -split "`r?`n" | Select-Object -First 1)
      $rows.Add("fail`tcompile`t$($case.FullName)`t$detail`t$($source)")
      break
    }
    $counts.compile++
    $objects.Add($object)
  }
  if (-not $allCompiled) { continue }

  if ($providerPaths.Contains([IO.Path]::GetFullPath($case.FullName))) {
    $counts.provider++
    $rows.Add("pass`tprovider`t$($case.FullName)`tprovider`tprovider")
    continue
  }

  $object = Join-Path $work ("case-{0}.obj" -f $ordinal)
  if ($objects.Count -eq 1 -and $expect.Sources.Count -eq 0 -and $extraSources.Count -eq 0) {
    $object = $objects[0]
  }

  if ($expect.CompileOnly -or $platformLink) {
    if ($platformLink) {
      $counts.platform_compile_only++
      $kind = 'platform-compile-only'
    } else {
      $counts.compile_only++
      $kind = 'compile-only'
    }
    $rows.Add("pass`t$kind`t$($case.FullName)`t`t$kind")
    continue
  }
  if ($isMultiSource) {
    $counts.multi_source++
  }
  if ($Mode -eq 'compile') {
    $rows.Add("pass`tcompile`t$($case.FullName)`t`tcompile")
    continue
  }

  $exe = Join-Path $work ("case-{0}.exe" -f $ordinal)
  $linkArgs = @('-I', $case.DirectoryName, '-o', $exe) + $extraCompileArgs
  $linkArgs += $objects
  $linked = Invoke-Bounded $resolvedCprime $linkArgs
  if ($linked.Exit -ne 0) {
    $counts.failed++
    $detail = ($linked.Stderr -split "`r?`n" | Select-Object -First 1)
    $rows.Add("fail`tlink`t$($case.FullName)`t$detail`tlink")
    continue
  }
  $counts.link++
  if ($Mode -eq 'link') {
    $classification = if ($isMultiSource) { 'multi-source-link' } else { 'link' }
    $rows.Add("pass`t$classification`t$($case.FullName)`t`t$classification")
    continue
  }

  $ran = Invoke-Bounded $exe @()
  if ($ran.Exit -ne $expect.Exit) {
    $counts.failed++
    $rows.Add("fail`trun-exit`t$($case.FullName)`texpected=$($expect.Exit) actual=$($ran.Exit)`trun")
    continue
  }
  if ($null -ne $expect.Stdout -and $ran.Stdout -ne $expect.Stdout) {
    $counts.failed++
    $rows.Add("fail`trun-stdout`t$($case.FullName)`texpected=[$($expect.Stdout)] actual=[$($ran.Stdout)]`trun")
    continue
  }
  $counts.run++
  $classification = if ($isMultiSource) { 'multi-source-run' } else { 'run' }
  $rows.Add("pass`t$classification`t$($case.FullName)`t`t$classification")
}

[IO.File]::WriteAllLines($report, $rows, [Text.UTF8Encoding]::new($false))
"cppcensus: mode=$Mode cases=$($cases.Count) compile=$($counts.compile) link=$($counts.link) run=$($counts.run) " +
  "compile-only=$($counts.compile_only) platform=$($counts.platform_compile_only) " +
  "multi-source=$($counts.multi_source) provider=$($counts.provider) " +
  "cxx20=$($counts.cxx20) failed=$($counts.failed)"
"report: $report"
if ($counts.failed -ne 0) { exit 1 }
