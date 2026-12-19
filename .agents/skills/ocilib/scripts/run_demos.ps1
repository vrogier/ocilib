# run_demos.ps1 — build OCILIB DLL, compile all demo/*.c and demo/*.cpp,
# load demo DDL objects, run every demo, report pass/fail.
#
# Usage (from the ocilib repo root):
#   powershell -NoProfile -ExecutionPolicy Bypass -File run_demos.ps1
# Optional env overrides: OCILIB_DEMO_DB / OCILIB_DEMO_USR / OCILIB_DEMO_PWD,
#   SQLPLUS (sqlplus.exe path), DEMO_SKIP (space-separated demo names to skip).

param(
    [string]$Repo   = (Get-Location).Path,
    [string]$OutDir = ".tmp\demos",
    [switch]$SkipBuild
)

$ErrorActionPreference = "Continue"
$repo = Resolve-Path $Repo
$out  = Join-Path $repo $OutDir
New-Item -ItemType Directory -Force -Path $out | Out-Null

if (-not $env:OCILIB_DEMO_DB)  { $env:OCILIB_DEMO_DB  = "192.168.0.11:1522/FREEPDB1" }
if (-not $env:OCILIB_DEMO_USR) { $env:OCILIB_DEMO_USR = "usr" }
if (-not $env:OCILIB_DEMO_PWD) { $env:OCILIB_DEMO_PWD = "pwd" }
$skip = @($env:DEMO_SKIP -split '\s+' | Where-Object { $_ })

$msvcEnv = Join-Path $repo "scripts\set_msvc_env.bat"
if (-not (Test-Path $msvcEnv)) { Write-Error "MSVC environment helper not found: $msvcEnv"; exit 1 }

function Invoke-Vs([string]$cmdline) {
    cmd /c "`"$msvcEnv`" -arch=amd64 && cd /d $repo && $cmdline" 2>&1 | Write-Verbose
}

# --- 1. Rebuild the DLL (release-mbcs x64 -> lib64/ocilib.{dll,lib}) -------------
if (-not $SkipBuild) {
    Write-Host "== Building ocilib.dll =="
    Invoke-Vs 'msbuild msvc\dll\ocilib_dll.sln /p:Configuration=release-mbcs /p:Platform=x64 /m /v:m'
    if (-not (Test-Path (Join-Path $repo "lib64\ocilib.dll"))) { Write-Error "DLL build failed"; exit 1 }
}

# --- 2. Compile all demos -----------------------------------------------------
$cflags  = '/nologo /W3 /MT /O1 -DOCI_IMPORT_LINKAGE -DOCI_CHARSET_MBCS -Iinclude -Iinclude\ocilibc'
$xxflags = '/nologo /W3 /MT /O1 /EHsc /std:c++17 -DOCI_IMPORT_LINKAGE -DOCI_CHARSET_MBCS -Iinclude -Iinclude\ocilibcpp'
$built = @(); $cfailed = @()

foreach ($f in Get-ChildItem (Join-Path $repo "demo\samples\c\*.c")) {
    $o = "$out\$($f.BaseName).obj"; $e = "$out\$($f.BaseName).exe"
    Invoke-Vs "cl $cflags /std:c11 /Fo`"$o`" /c `"$f`" > `"$o.log`" 2>&1"
    if (Test-Path $o) { Invoke-Vs "cl /nologo /Fe`"$e`" `"$o`" lib64\ocilib.lib > `"$e.linklog`" 2>&1" }
    if (Test-Path $e) { $built += $e } else { $cfailed += $f.Name }
}
foreach ($f in Get-ChildItem (Join-Path $repo "demo\samples\cpp\*.cpp")) {
    $o = "$out\$($f.BaseName)_cpp.obj"; $e = "$out\$($f.BaseName)_cpp.exe"
    Invoke-Vs "cl $xxflags /Fo`"$o`" /c `"$f`" > `"$o.log`" 2>&1"
    if (Test-Path $o) { Invoke-Vs "cl /nologo /Fe`"$e`" `"$o`" lib64\ocilib.lib > `"$e.linklog`" 2>&1" }
    if (Test-Path $e) { $built += $e } else { $cfailed += $f.Name }
}

Copy-Item (Join-Path $repo "lib64\ocilib.dll") $out -Force
Write-Host "== Built $($built.Count) demos; compile failures: $($cfailed -join ', ') =="

# --- 3. Load DDL (init section only, above '-- Cleanup') ----------------------
$sqlplus = if ($env:SQLPLUS) { $env:SQLPLUS } else { "sqlplus" }
$connstr = "$env:OCILIB_DEMO_USR/$env:OCILIB_DEMO_PWD@$env:OCILIB_DEMO_DB"
foreach ($s in Get-ChildItem (Join-Path $repo "demo\samples\sql\*.sql")) {
    if ($s.Name -eq "sharding.sql") { continue }   # needs a real sharded deployment
    $init = Join-Path $out ("init_" + $s.Name)
    $lines = Get-Content $s
    $cut = ($lines | Select-String '^-- Cleanup' | Select-Object -First 1).LineNumber
    if ($cut) { $lines = $lines[0..($cut-2)] }
    Set-Content $init ($lines -join "`n")
    & $sqlplus -S $connstr "@$init" | Out-Null
}

# --- 4. Run each demo ---------------------------------------------------------
$results = @()
foreach ($exe in Get-ChildItem $out\*.exe) {
    $name = $exe.BaseName
    if ($skip -contains $name) { continue }
    $job = Start-Job -ScriptBlock {
        param($exe, $db, $usr, $pwd)
        $env:OCILIB_DEMO_DB = $db; $env:OCILIB_DEMO_USR = $usr; $env:OCILIB_DEMO_PWD = $pwd
        if ($exe.Name -match '^ocilib_demo(_cpp)?\.exe$') { & $exe.FullName $db $usr $pwd 2>&1 }
        else { & $exe.FullName 2>&1 }
    } -ArgumentList $exe, $env:OCILIB_DEMO_DB, $env:OCILIB_DEMO_USR, $env:OCILIB_DEMO_PWD
    if (-not (Wait-Job $job -Timeout 60)) { Stop-Job $job; $results += [pscustomobject]@{Demo=$name; Status="TIMEOUT"; Detail=""} ; Remove-Job $job -Force; continue }
    $out_txt = (Receive-Job $job) -join "`n"; Remove-Job $job
    $errs = ($out_txt | Select-String -Pattern 'Error occurred at|ORA-\d+|FAILED').Count
    $status = if ($errs -gt 0) { "ERR($errs)" } else { "OK" }
    $detail = ($out_txt | Select-String -Pattern 'ORA-\d+|FAILED|errors' | Select-Object -First 2) -join ' | '
    $results += [pscustomobject]@{Demo=$name; Status=$status; Detail=$detail}
}

# --- 5. Report ----------------------------------------------------------------
$results | Sort-Object Demo | Format-Table -AutoSize
Write-Host "`nEnv-dependent (expected to fail on a plain standalone DB): sharding*, instance*, file (needs test.txt on the DB server), err*/err_ctx/err_warning (intentional ORA-12154), abort* (ORA-01013 expected)."
