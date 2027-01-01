# Rivellon Renewed setup (Windows). Started by RivellonRenewed-Setup.cmd in the game folder; lives in
# <game>\RivellonRenewed\setup.ps1. Windows PowerShell 5.1, no other requirements.
#
#   (no switch)  menu: install dgVoodoo2 / uninstall Rivellon Renewed / quit
#   -Install     puts dgVoodoo2's DirectX files (shipped in RivellonRenewed\dgvoodoo2, SHA-256
#                checked) into the game folder
#   -Uninstall   removes Rivellon Renewed and the dgVoodoo2 files this script installed
#   -NoPause     no "press a key" at the end (automated tests)
#
# dgVoodoo2 (by Dege, https://github.com/dege-diosg/dgVoodoo2) comes unchanged with the mod; its
# author allows that for game mods (RivellonRenewed\licenses\dgVoodoo2.txt). Nothing is downloaded.
# Files this script did not put into the game folder are never touched.
[CmdletBinding()]
param([switch]$Install, [switch]$Uninstall, [switch]$NoPause)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2

$DgVoodooVersion = '2.87.8'
# Files in RivellonRenewed\dgvoodoo2 and their SHA-256 (tools/release/New-Release.ps1 checks the
# release against them), and the SHA-256 of the versions earlier setups installed (2.87.5 in v0.01,
# 2.87.6 in v0.02 and v0.03) - those it updates and uninstalls too. KeepExisting: a file already in
# the game folder stays, whatever it holds (the mod edits dgVoodoo.conf at every start).
$DgVoodooFiles = @(
    @{ Name = 'DDraw.dll';       Sha256 = '3CA5E2EA7CBCB9565D9D6A4BB4030C83C06170052A9B4F3552274C5360024AB7'; KeepExisting = $false
       Earlier = @('612A24408A090A3C6F3886557FA18034EE742E94AD0A40EBDF854D2816176C2E',
                   'F68CD82BFB585C9B6676C6282B0FAC713C9567EAE624BC991C5BCFE5881C7BEF') },
    @{ Name = 'D3DImm.dll';      Sha256 = '930E9061F3A476B9A7B33ED80DF44AE8A9A9A712D05A3E3E2F07A4B22E9C8B74'; KeepExisting = $false
       Earlier = @('93C534F2D17419EA78F15551F7E0AAC78B3C503733A840914FA063708A5AFE8E',
                   '85AA1D15D6880DBE927458F6A045A631264BA128528010B7296EC5C3A640E0AC') },
    @{ Name = 'dgVoodooCpl.exe'; Sha256 = '43073AA81F42631ED876CD0D6BE21E64E2AF186AA3980B634240AD535CCCFDD3'; KeepExisting = $false
       Earlier = @('87FB878166DCAEF3E75FF170DE030527C73F5C9B164C5943DA13F8A97B0B75C6',
                   'DB43FD68878DE5A088897CC2DBABC4B2254CFC32BB29A3D2C2DC60E5512EB9A1') },
    @{ Name = 'dgVoodoo.conf';   Sha256 = '45CC0EB8E6ED4F067ACA1B2E4AC1268DFBD164BBBD06D264C53E8A60642C4DBF'; KeepExisting = $true
       Earlier = @() }
)
$AsiLoaderSha256 = 'EC2F4824ECA58DD40F425756A4A7CEC77B8E381F21D11D7C846EC4B339B617AB'
# Loaders earlier releases shipped, which the uninstaller removes too (none yet: every release so
# far ships 9.7.4).
$AsiLoaderEarlierSha256 = @()

$ModDir = $PSScriptRoot
$GameDir = Split-Path -Parent $ModDir
$DgVoodooDir = Join-Path $ModDir 'dgvoodoo2'            # shipped with the mod
$Marker = Join-Path $ModDir 'dgvoodoo-installed.txt'  # files this script installed, one per line

function Say([string]$text, [string]$color = 'Gray') { Write-Host $text -ForegroundColor $color }
function Step([int]$n, [int]$of, [string]$text) { Write-Host ''; Write-Host "[$n/$of] $text" -ForegroundColor Cyan }
function Fail([string]$text) { throw $text }
function Hash([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash }
function Get-InstalledBySetup {
    if (-not (Test-Path -LiteralPath $Marker)) { return @() }
    @(Get-Content -LiteralPath $Marker -Encoding UTF8 | Where-Object { $_ } | Select-Object -Unique)
}

function Test-GameFolder {
    if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'div.exe'))) {
        Fail "div.exe not found in $GameDir. Unpack the Rivellon Renewed zip into the Divine Divinity folder (the one with div.exe) and start RivellonRenewed-Setup.cmd there."
    }
    if (Get-Process -Name div -ErrorAction SilentlyContinue) { Fail 'Divine Divinity is running. Quit the game first.' }
    Say "Game folder: $GameDir"
}

function Install-DgVoodoo {
    $steps = 4
    Step 1 $steps 'Checking the game folder'
    Test-GameFolder

    Step 2 $steps 'Checking for an existing dgVoodoo2'
    $todo = @()
    $ours = Get-InstalledBySetup
    foreach ($f in $DgVoodooFiles) {
        $target = Join-Path $GameDir $f.Name
        if (-not (Test-Path -LiteralPath $target)) { $todo += $f; continue }
        if ($f.KeepExisting) { Say "  $($f.Name): already there, kept"; continue }
        $hash = Hash $target
        if ($hash -eq $f.Sha256) { Say "  $($f.Name): dgVoodoo2 $DgVoodooVersion already there"; continue }
        if ($f.Name -in $ours -and $hash -in $f.Earlier) { Say "  $($f.Name): an earlier dgVoodoo2 from this setup - will be updated"; $todo += $f; continue }
        Fail "$($f.Name) in the game folder is not dgVoodoo2 $DgVoodooVersion (another version or another program). Nothing was changed. Remove or rename it yourself if you want this setup to install dgVoodoo2 $DgVoodooVersion."
    }
    if ($todo.Count -eq 0) {
        Say ''
        Say "dgVoodoo2 $DgVoodooVersion is already installed - nothing to do." 'Green'
        return
    }

    Step 3 $steps "Checking the dgVoodoo2 $DgVoodooVersion files that came with the mod (SHA-256)"
    # All of them before the first one is copied: a damaged download changes nothing.
    $content = @{}
    foreach ($f in $todo) {
        $source = Join-Path $DgVoodooDir $f.Name
        if (-not (Test-Path -LiteralPath $source)) {
            Fail "RivellonRenewed\dgvoodoo2\$($f.Name) is missing. Nothing was changed. Unpack the whole Rivellon Renewed zip into the game folder again; if the file vanishes again, look into the history of your antivirus program."
        }
        $actual = Hash $source
        if ($actual -ne $f.Sha256) {
            Fail "RivellonRenewed\dgvoodoo2\$($f.Name) is not the file of dgVoodoo2 $DgVoodooVersion (SHA-256 $actual, expected $($f.Sha256)). Nothing was changed. Download the Rivellon Renewed zip again."
        }
        $content[$f.Name] = [IO.File]::ReadAllBytes($source)
        Say "  $($f.Name): OK" 'Green'
    }

    Step 4 $steps 'Copying the dgVoodoo2 files into the game folder'
    $installed = @()
    try {
        foreach ($f in $todo) {
            $target = Join-Path $GameDir $f.Name
            $part = "$target.part"
            [IO.File]::WriteAllBytes($part, $content[$f.Name])
            Move-Item -LiteralPath $part -Destination $target -Force  # replaces an earlier version
            $installed += $f.Name
            Say "  $($f.Name)"
        }
    } finally {
        if ($installed.Count -gt 0) { Add-Content -LiteralPath $Marker -Value $installed -Encoding UTF8 }
    }
    Say ''
    Say "dgVoodoo2 $DgVoodooVersion installed. Start the game as usual (through Steam or div.exe)." 'Green'
    Say 'Rivellon Renewed sets borderless full screen, no watermark and aspect-correct scaling at every start ([DgVoodoo] in RivellonRenewed.ini).'
}

function Remove-IfThere([string]$name, [string]$why = '') {
    $path = Join-Path $GameDir $name
    if (-not (Test-Path -LiteralPath $path)) { return }
    Remove-Item -LiteralPath $path -Recurse -Force
    Say "  removed $name$why"
}

function Uninstall-Mod {
    $steps = 3
    Step 1 $steps 'Checking the game folder'
    Test-GameFolder

    Step 2 $steps 'Removing dgVoodoo2 (only the files this setup installed)'
    if (Test-Path -LiteralPath $Marker) {
        foreach ($name in (Get-InstalledBySetup)) {
            $f = $DgVoodooFiles | Where-Object { $_.Name -eq $name }
            $path = Join-Path $GameDir $name
            if (-not $f -or -not (Test-Path -LiteralPath $path)) { continue }
            if (-not $f.KeepExisting -and (Hash $path) -notin (@($f.Sha256) + $f.Earlier)) { Say "  kept $name (changed since the setup installed it)" 'Yellow'; continue }
            Remove-IfThere $name
        }
    } else {
        Say '  none installed by this setup'
    }

    Step 3 $steps 'Removing Rivellon Renewed'
    $loader = Join-Path $GameDir 'winmm.dll'
    if ((Test-Path -LiteralPath $loader) -and (Hash $loader) -in (@($AsiLoaderSha256) + $AsiLoaderEarlierSha256)) {
        Remove-IfThere 'winmm.dll' ' (Ultimate ASI Loader)'
    } elseif (Test-Path -LiteralPath $loader) {
        Say '  kept winmm.dll (not the ASI loader that came with Rivellon Renewed)' 'Yellow'
    }
    foreach ($name in 'RivellonRenewed.asi', 'RivellonRenewed.exe', 'RivellonRenewed.ini', 'RivellonRenewed.ini.old', 'RivellonRenewed.log', 'RivellonRenewed.prev.log') {
        Remove-IfThere $name
    }
    # Last: this folder holds the running script itself (PowerShell has read it already).
    Remove-IfThere 'RivellonRenewed'
    Say ''
    Say 'Rivellon Renewed is uninstalled; the game runs as the original again. config.div was never changed.' 'Green'
    foreach ($copy in Get-ChildItem -LiteralPath $GameDir -Directory -Filter 'savegames-backup-v*') {
        Say "The copy of your savegames stays: $($copy.Name)"
    }
    Say 'RivellonRenewed-Setup.cmd removes itself when this window closes.'
}

$code = 0
try {
    Say "Rivellon Renewed setup" 'White'
    if (-not $Install -and -not $Uninstall) {
        Say ''
        Say '  1  Install dgVoodoo2 (recommended on Windows: borderless full screen, sharp scaling)'
        Say '  2  Uninstall Rivellon Renewed (and the dgVoodoo2 files this setup installed)'
        Say '  Q  Quit'
        do { $choice = (Read-Host 'Choice').Trim().ToUpperInvariant() } until ($choice -in '1', '2', 'Q')
        $Install = $choice -eq '1'
        $Uninstall = $choice -eq '2'
    }
    if ($Install) { Install-DgVoodoo }
    elseif ($Uninstall) { Uninstall-Mod; $code = 10 }
} catch {
    Say ''
    Say "ERROR: $($_.Exception.Message)" 'Red'
    $code = 1
}
if (-not $NoPause) { Say ''; Read-Host 'Press Enter to close' | Out-Null }
exit $code
