# Builds a Rivellon Renewed release zip from a committed state of the repository.
#
#   .\tools\release\New-Release.ps1 [-Ref HEAD] [-Suffix rc1] [-OutDir build\dist]
#
# 1. Exports the commit -Ref with git archive (only committed files - uncommitted changes are
#    never in a release) and builds it there (x86 Release, unit tests must pass).
# 2. Fetches Ultimate ASI Loader from its official GitHub release and its license from the
#    repository at the release commit; every download is checked against a pinned SHA-256, the
#    loader DLL against $AsiLoaderSha256 in setup/setup.ps1 (the uninstaller recognizes it by it).
#    dgVoodoo2 likewise from its official release; its files must match $DgVoodooFiles in
#    setup/setup.ps1 and are shipped unchanged.
# 3. Scans every file that goes into the zip with Windows Defender (report only, nothing is
#    removed) and stops if it flags one - a flagged winmm.dll would be deleted on the players' PCs.
# 4. Packs RivellonRenewed-<version>[-<suffix>].zip (layout: docs/dev/workflow.md, "Release zip")
#    and writes its SHA-256 (<zip>.sha256) and the commit it was built from (<zip>.commit)
#    next to it; publishing: Publish-Release.ps1. The same files go into one program,
#    RivellonRenewed-<version>[-<suffix>].exe, which RivellonRenewed.exe downloads as an update.
# 5. Builds <name>-nexus.zip: the same release without internet code (MOD_ONLINE=OFF), because
#    Nexus Mods does not allow files that update themselves.
# Windows PowerShell 5.1; needs git, cmake and the MSVC build tools (docs/dev/workflow.md).
[CmdletBinding()]
param(
    [string] $Ref = 'HEAD',
    [string] $Suffix = '',          # e.g. rc1 for a release candidate
    [string] $OutDir = (Join-Path $PSScriptRoot '..\..\build\dist')
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2

# Ultimate ASI Loader (MIT, by ThirteenAG), x86 build without PDB; SHA-256 = GitHub digest.
$LoaderVersion = '9.7.4'
$LoaderZipUrl = 'https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/download/v9.7.4/Ultimate-ASI-Loader-NoPDB.zip'
$LoaderZipSha256 = '14B3A1AD018899571AC9AA01482977F3C6D49E6CBA99F552D01C5ACACD1315E1'
# The release zip has no license file; taken from the commit the tag v9.7.4 points to.
$LoaderLicenseUrl = 'https://raw.githubusercontent.com/ThirteenAG/Ultimate-ASI-Loader/6b440669144c4a0bef5718ab155df160d231cd42/license'
$LoaderLicenseSha256 = 'CECA73C504E39084B0B80D2A437AEA9988313D1915418D3C629C3E4A8313F5A1'

# dgVoodoo2 (by Dege; readme, "Redistribution rights": unmodified files may be shipped with a game
# mod, setup/dgVoodoo2-notice.txt); SHA-256 = GitHub digest. Version and file hashes: setup.ps1.
$DgVoodooVersion = '2.87.8'
$DgVoodooZipUrl = 'https://github.com/dege-diosg/dgVoodoo2/releases/download/v2.87.8/dgVoodoo2_87_8.zip'
$DgVoodooZipSha256 = '8F711A0CADD8D9B74A5092C2CC2805A07C5ACE9940D5ACD5E2EAF8007C979B9F'
# Name in RivellonRenewed\dgvoodoo2 -> path in the archive.
$DgVoodooFiles = [ordered]@{
    'DDraw.dll'       = 'MS\x86\DDraw.dll'
    'D3DImm.dll'      = 'MS\x86\D3DImm.dll'
    'dgVoodooCpl.exe' = 'dgVoodooCpl.exe'
    'dgVoodoo.conf'   = 'dgVoodoo.conf'
}

$Stem = 'RivellonRenewed'

function Say([string]$text, [string]$color = 'Gray') { Write-Host $text -ForegroundColor $color }
function Hash([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash }
function Invoke-Tool([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$exe $($arguments -join ' ') failed (exit code $LASTEXITCODE)" }
}
function Get-Checked([string]$url, [string]$file, [string]$sha256) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -Uri $url -OutFile $file -UseBasicParsing -UserAgent 'RivellonRenewed-Release'
    $actual = Hash $file
    if ($actual -ne $sha256) { throw "$url has SHA-256 $actual, expected $sha256" }
    Say "  $(Split-Path -Leaf $file): SHA-256 ok"
}

$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$commit = (& git -C $repo rev-parse --verify "$Ref^{commit}").Trim()
if ($LASTEXITCODE -ne 0) { throw "Unknown ref: $Ref" }
if (& git -C $repo status --porcelain) { Say "Uncommitted changes in $repo are not part of the release (built from $Ref)." 'Yellow' }
$commitTime = [DateTimeOffset]::Parse((& git -C $repo log -1 --format=%cI $commit).Trim())

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path
$work = Join-Path $OutDir 'work'
if (Test-Path -LiteralPath $work) { Remove-Item -LiteralPath $work -Recurse -Force }
$src = Join-Path $work 'src'
$downloads = Join-Path $work 'downloads'
New-Item -ItemType Directory -Force -Path $src, $downloads | Out-Null

Say "[1/5] Exporting $commit" 'Cyan'
$archive = Join-Path $work 'src.zip'
Invoke-Tool git @('-C', $repo, 'archive', '--format=zip', '-o', $archive, $commit)
Expand-Archive -LiteralPath $archive -DestinationPath $src
$cmakeLists = Get-Content -LiteralPath (Join-Path $src 'CMakeLists.txt') -Raw
if ($cmakeLists -notmatch 'set\(MOD_VERSION "([^"]+)"\)') { throw 'MOD_VERSION not found in CMakeLists.txt' }
$version = $Matches[1]
if ($cmakeLists -notmatch "set\(MOD_FILE_STEM `"$Stem`"\)") { throw "MOD_FILE_STEM is not $Stem" }
$setupScript = Get-Content -LiteralPath (Join-Path $src 'setup\setup.ps1') -Raw
if ($setupScript -notmatch "\`$AsiLoaderSha256 = '([0-9A-F]{64})'") { throw '$AsiLoaderSha256 not found in setup/setup.ps1' }
$loaderDllSha256 = $Matches[1]
if ($setupScript -notmatch "\`$DgVoodooVersion = '$([regex]::Escape($DgVoodooVersion))'") { throw "setup/setup.ps1 is not for dgVoodoo2 $DgVoodooVersion" }
$dgVoodooSha256 = @{}
foreach ($m in [regex]::Matches($setupScript, "@\{ Name = '([^']+)';\s*Sha256 = '([0-9A-F]{64})'")) { $dgVoodooSha256[$m.Groups[1].Value] = $m.Groups[2].Value }
if ((@($dgVoodooSha256.Keys | Sort-Object) -join '|') -ne (@($DgVoodooFiles.Keys | Sort-Object) -join '|')) { throw 'The dgVoodoo2 files of setup/setup.ps1 and of this script differ' }
$name = "$Stem-$version" + $(if ($Suffix) { "-$Suffix" } else { '' })
Say "  version $version, release $name"

Say '[2/5] Building (x86 Release) and running the unit tests' 'Cyan'
$build = Join-Path $src 'build'
Invoke-Tool cmake @('-S', $src, '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'Win32')
Invoke-Tool cmake @('--build', $build, '--config', 'Release')
Invoke-Tool ctest @('-C', 'Release', '--test-dir', $build, '-j', '6', '--output-on-failure')

Say "[3/5] Fetching Ultimate ASI Loader $LoaderVersion and dgVoodoo2 $DgVoodooVersion" 'Cyan'
$loaderZip = Join-Path $downloads 'Ultimate-ASI-Loader-NoPDB.zip'
Get-Checked $LoaderZipUrl $loaderZip $LoaderZipSha256
$loaderLicense = Join-Path $downloads 'Ultimate-ASI-Loader-license.txt'
Get-Checked $LoaderLicenseUrl $loaderLicense $LoaderLicenseSha256
Expand-Archive -LiteralPath $loaderZip -DestinationPath (Join-Path $downloads 'loader')
$loaderDll = Join-Path $downloads 'loader\dinput8.dll'
if ((Hash $loaderDll) -ne $loaderDllSha256) { throw "dinput8.dll is not the loader setup.ps1 expects (`$AsiLoaderSha256 $loaderDllSha256)" }
$dgVoodooZip = Join-Path $downloads 'dgVoodoo2.zip'
Get-Checked $DgVoodooZipUrl $dgVoodooZip $DgVoodooZipSha256
$dgVoodooDir = Join-Path $downloads 'dgvoodoo2'
Expand-Archive -LiteralPath $dgVoodooZip -DestinationPath $dgVoodooDir
foreach ($file in $DgVoodooFiles.Keys) {
    if ((Hash (Join-Path $dgVoodooDir $DgVoodooFiles[$file])) -ne $dgVoodooSha256[$file]) { throw "$file is not the dgVoodoo2 file setup.ps1 expects ($($dgVoodooSha256[$file]))" }
}

Say '[4/5] Scanning the files with Windows Defender' 'Cyan'
$versionFile = Join-Path $work 'version.txt'
[IO.File]::WriteAllText($versionFile, "$version`r`n")
# Path in the zip (= in the game folder) -> source file.
$entries = [ordered]@{
    'winmm.dll'                                   = $loaderDll
    "$Stem.asi"                                   = Join-Path $build "Release\$Stem.asi"
    "$Stem.exe"                                   = Join-Path $build "Release\$Stem.exe"
    "$Stem.ini"                                   = Join-Path $src "config\$Stem.ini"
    "$Stem-Setup.cmd"                             = Join-Path $src "setup\$Stem-Setup.cmd"
    # The untouched INI and the version, as the program writes them: whoever unpacks the zip by hand keeps
    # the settings at the next update just the same.
    "$Stem/$Stem.default.ini"                     = Join-Path $src "config\$Stem.ini"
    "$Stem/version.txt"                           = $versionFile
    "$Stem/setup.ps1"                             = Join-Path $src 'setup\setup.ps1'
    "$Stem/licenses/$Stem.txt"                    = Join-Path $src 'LICENSE'
    "$Stem/licenses/Ultimate-ASI-Loader.txt"      = $loaderLicense
    "$Stem/licenses/dgVoodoo2.txt"                = Join-Path $src 'setup\dgVoodoo2-notice.txt'
    # Linked into RivellonRenewed.asi; BSD-2 asks for its notice with every binary. From the pinned
    # FetchContent checkout (CMakeLists.txt). stb_truetype is used under its public-domain option.
    "$Stem/licenses/MinHook.txt"                  = Join-Path $build '_deps\minhook-src\LICENSE.txt'
}
# Not next to winmm.dll: on the Steam Deck the zip is unpacked too, and a DDraw.dll in the game
# folder could be loaded instead of Proton's (dgVoodoo2 crashes there). Only the setup copies them.
foreach ($file in $DgVoodooFiles.Keys) {
    $entries["$Stem/dgvoodoo2/$file"] = Join-Path $dgVoodooDir $DgVoodooFiles[$file]
}
foreach ($font in Get-ChildItem -LiteralPath (Join-Path $src 'assets\fonts') -File | Sort-Object Name) {
    $entries["$Stem/fonts/$($font.Name)"] = $font.FullName
}
$defender = Join-Path $env:ProgramFiles 'Windows Defender\MpCmdRun.exe'
if (-not (Test-Path -LiteralPath $defender)) { throw "Windows Defender not found ($defender) - cannot check the release files" }
$flagged = @()
foreach ($path in $entries.Keys) {
    # -DisableRemediation: report only. Exit code 0 = clean, 2 = threat found.
    $report = & $defender -Scan -ScanType 3 -File $entries[$path] -DisableRemediation
    if ($LASTEXITCODE -eq 2) {
        $threat = if (($report -join "`n") -match '(?m)^\s*Threat\s*:\s*(.+?)\s*$') { $Matches[1] } else { 'threat' }
        $flagged += "$path ($threat)"
    } elseif ($LASTEXITCODE -ne 0) {
        throw "Windows Defender could not scan $path (exit code $LASTEXITCODE): $($report -join ' ')"
    }
}
if ($flagged) { throw "Windows Defender flags: $($flagged -join ', ') - such a zip must not be released" }
Say "  $($entries.Count) files: no threat found"

Say "[5/5] Packing $name.zip" 'Cyan'
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
function New-Zip([string]$zip, $entries) {
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip }
    $archiveOut = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($path in $entries.Keys) {
            $file = $entries[$path]
            if (-not (Test-Path -LiteralPath $file)) { throw "Missing: $file" }
            $entry = $archiveOut.CreateEntry($path, [IO.Compression.CompressionLevel]::Optimal)
            $entry.LastWriteTime = $commitTime  # same timestamps for every build of a commit
            $out = $entry.Open()
            try { $in = [IO.File]::OpenRead($file); try { $in.CopyTo($out) } finally { $in.Dispose() } } finally { $out.Dispose() }
        }
    } finally { $archiveOut.Dispose() }

    # Read the zip back: exactly the planned entries, each identical to its source.
    $check = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $names = @($check.Entries | ForEach-Object { $_.FullName })
        if (($names -join '|') -ne (@($entries.Keys) -join '|')) { throw "Zip entries differ from the plan: $($names -join ', ')" }
        $sha = [Security.Cryptography.SHA256]::Create()
        foreach ($e in $check.Entries) {
            $s = $e.Open()
            try { $packed = [BitConverter]::ToString($sha.ComputeHash($s)).Replace('-', '') } finally { $s.Dispose() }
            if ($packed -ne (Hash $entries[$e.FullName])) { throw "$($e.FullName) in the zip differs from its source" }
        }
    } finally { $check.Dispose() }
}

$zip = Join-Path $OutDir "$name.zip"
New-Zip $zip $entries

# The same files in one program (tools/launcher/pack.cpp): downloaded, started, installed.
$unpacked = Join-Path $work 'unpacked'
[IO.Compression.ZipFile]::ExtractToDirectory($zip, $unpacked)
$single = Join-Path $OutDir "$name.exe"
Invoke-Tool (Join-Path $build 'Release\ddmod_pack.exe') @((Join-Path $build "Release\$Stem.exe"), $unpacked, $single)
$report = & $defender -Scan -ScanType 3 -File $single -DisableRemediation
if ($LASTEXITCODE -ne 0) { throw "Windows Defender does not pass $single (exit code $LASTEXITCODE): $($report -join ' ')" }
$singleSha256 = Hash $single
[IO.File]::WriteAllText("$single.sha256", "$($singleSha256.ToLowerInvariant())  $name.exe`n")

# Nexus Mods does not allow files that update themselves: the same release without internet code.
$quiet = Join-Path $work 'quiet'
Invoke-Tool cmake @('-S', $src, '-B', $quiet, '-G', 'Visual Studio 17 2022', '-A', 'Win32', '-DMOD_ONLINE=OFF')
Invoke-Tool cmake @('--build', $quiet, '--config', 'Release', '--target', 'ddmod', 'ddmod_launcher')
$quietIni = Join-Path $work "$Stem.ini"
$ini = [IO.File]::ReadAllText((Join-Path $src "config\$Stem.ini"))
$withoutCheck = [regex]::Replace($ini, '(?m)^; Asks GitHub [^\n]*\n(?:;[^\n]*\n)*UpdateCheck=[^\n]*\n', '')
$withoutCheck = $withoutCheck.Replace(', and so does the one for a new version ([General] UpdateCheck)', '').Replace(' and no word of a new version', '')
if ($withoutCheck -eq $ini -or $withoutCheck -match 'UpdateCheck') { throw 'UpdateCheck and its comment not found in the INI' }
[IO.File]::WriteAllText($quietIni, $withoutCheck)
$entries["$Stem.asi"] = Join-Path $quiet "Release\$Stem.asi"
$entries["$Stem.exe"] = Join-Path $quiet "Release\$Stem.exe"
$entries["$Stem.ini"] = $quietIni
$entries["$Stem/$Stem.default.ini"] = $quietIni
foreach ($file in $entries["$Stem.asi"], $entries["$Stem.exe"]) {
    if ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($file)) -match '(?i)winhttp|api\.github\.com') { throw "$file still holds internet code" }
    $report = & $defender -Scan -ScanType 3 -File $file -DisableRemediation
    if ($LASTEXITCODE -ne 0) { throw "Windows Defender does not pass $file (exit code $LASTEXITCODE): $($report -join ' ')" }
}
$nexus = Join-Path $OutDir "$name-nexus.zip"
New-Zip $nexus $entries

$zipSha256 = Hash $zip
[IO.File]::WriteAllText("$zip.sha256", "$($zipSha256.ToLowerInvariant())  $name.zip`n")
[IO.File]::WriteAllText("$zip.commit", "$commit`n")  # Publish-Release.ps1 tags this commit
Remove-Item -LiteralPath $work -Recurse -Force
Say ''
Say "$zip" 'Green'
Say "  commit  $commit"
Say "  SHA-256 $zipSha256"
Say "$single" 'Green'
Say "  SHA-256 $singleSha256"
Say "$nexus (for Nexus Mods, not for GitHub)" 'Green'
Say "  SHA-256 $(Hash $nexus)"
foreach ($path in $entries.Keys) { Say "  $path" }
