# Finds garbled characters (text read with the wrong code page) before and after something is published.
#
#   .\tools\release\Test-Encoding.ps1 [-Ref <commit>]        every text file of a commit (default HEAD)
#   .\tools\release\Test-Encoding.ps1 -File notes.md         one file on disk
#   .\tools\release\Test-Encoding.ps1 -Live [-Version 0.02]  what GitHub serves: README.md, CHANGELOG.md and
#       docs\*.md of main must equal origin/main byte for byte, and the text of the release (default: the
#       latest) must be clean. Needs gh.
#
# An error is: not valid UTF-8, a replacement character (U+FFFD), or characters that turn into other sensible
# ones when they are written back in a Windows code page (1252, 850, 437) and read as UTF-8 - the mark of text
# that was read with the wrong code page. Exit code 1 on any error. Keep this file pure ASCII:
# Windows PowerShell 5.1 reads scripts without a BOM as ANSI.
[CmdletBinding()]
param([string] $Ref = 'HEAD', [string] $File = '', [switch] $Live, [string] $Version = '')

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$strict = New-Object Text.UTF8Encoding $false, $true
$throw = [Text.EncoderFallback]::ExceptionFallback
$pages = 1252, 850, 437 | ForEach-Object { [Text.Encoding]::GetEncoding($_, $throw, [Text.DecoderFallback]::ExceptionFallback) }
$script:errors = 0

function Add-Problem([string]$text) { $script:errors++; Write-Host "  $text" -ForegroundColor Red }

# The original of a garbled run of characters, or '' when the run is fine.
function Get-Original([string]$run) {
    foreach ($page in $pages) {
        try { $back = $strict.GetString($page.GetBytes($run)) } catch { continue }
        # Latin and Cyrillic letters, punctuation, arrows, mathematical signs, box drawing, symbols, emoji.
        if ($back -match '^([\u00A0-\u024F\u0400-\u045F\u2000-\u27BF\uFE0F]|[\uD83C-\uD83E][\uDC00-\uDFFF])+$') { return $back }
    }
    return ''
}

function Test-Bytes([string]$name, [byte[]]$bytes) {
    try { $text = $strict.GetString($bytes) } catch { Add-Problem "${name}: not valid UTF-8"; return }
    $lineNo = 0
    foreach ($line in $text -split "`n") {
        $lineNo++
        if ($line.IndexOf([char]0xFFFD) -ge 0) { Add-Problem "${name}:${lineNo}: replacement character" }
        foreach ($m in [regex]::Matches($line, '[^\x00-\x7F]{2,}')) {
            # Every start and length: a garbled pair can stand beside a sound character.
            $found = $false
            for ($i = 0; $i -lt $m.Length - 1 -and -not $found; $i++) {
                foreach ($n in 2, 3, 4) {
                    if ($i + $n -gt $m.Length) { continue }
                    $part = $m.Value.Substring($i, $n)
                    $original = Get-Original $part
                    if ($original) { Add-Problem "${name}:${lineNo}: '$part' was probably '$original'"; $found = $true; break }
                }
            }
        }
    }
}

# Bytes as git holds them; the PowerShell pipeline would decode them.
function Get-Bytes([string]$exe, [string]$arguments) {
    $info = New-Object Diagnostics.ProcessStartInfo $exe, $arguments
    $info.WorkingDirectory = $repo; $info.UseShellExecute = $false; $info.RedirectStandardOutput = $true
    $process = [Diagnostics.Process]::Start($info)
    $memory = New-Object IO.MemoryStream
    $process.StandardOutput.BaseStream.CopyTo($memory)
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) { throw "$exe $arguments failed (exit code $($process.ExitCode))" }
    return ,$memory.ToArray()
}
function Get-Names([string]$commit, [string]$pattern) {
    @($strict.GetString((Get-Bytes 'git' "ls-tree -r -z --name-only $commit")) -split "`0" | Where-Object { $_ -match $pattern })
}

if ($File) {
    Test-Bytes $File ([IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $File).Path))
} elseif ($Live) {
    $gh = Get-Command gh -ErrorAction SilentlyContinue
    $gh = if ($gh) { $gh.Source } else { Join-Path $env:ProgramFiles 'GitHub CLI\gh.exe' }
    Get-Bytes 'git' 'fetch -q origin main' | Out-Null
    $slug = (& git -C $repo remote get-url origin).Trim() -replace '^.*github\.com[:/]', '' -replace '\.git$', ''
    foreach ($name in Get-Names 'origin/main' '^(README|CHANGELOG)\.md$|^docs/(versions/)?[^/]+\.md$') {
        $served = Get-Bytes $gh "api -H `"Accept: application/vnd.github.raw`" `"repos/$slug/contents/${name}?ref=main`""
        $ours = Get-Bytes 'git' "show `"origin/main:$name`""
        if ([Convert]::ToBase64String($served) -ne [Convert]::ToBase64String($ours)) { Add-Problem "${name}: GitHub serves other bytes than origin/main" }
        Test-Bytes "GitHub: $name" $served
    }
    $release = if ($Version) { "tags/v$Version" } else { 'latest' }
    Test-Bytes "GitHub: release $release" (Get-Bytes $gh "api repos/$slug/releases/$release --jq .name,.body")
} else {
    foreach ($name in Get-Names $Ref '(\.(md|txt|ini|cmd|ps1|psm1|sh|py|cpp|c|h|hpp|rc|in|cmake|yml|json)|LICENSE|\.gitignore)$') {
        Test-Bytes $name (Get-Bytes 'git' "show `"${Ref}:$name`"")
    }
}
if ($script:errors) { Write-Host "$($script:errors) problem(s) with characters" -ForegroundColor Red; exit 1 }
Write-Host 'Characters: all fine' -ForegroundColor Green
exit 0
