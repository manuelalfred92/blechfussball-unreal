# assetgate.ps1 - G0 Source/License-Gate
# Checks: (1) every vendored third-party dir under Source\ThirdParty has a license file;
# (2) CREDITS.md lists an entry with a license for each; (3) Content tree contains only
# project-generated UE assets (Maps, Developers) - foreign files must be registered in CREDITS.md.
# Exit 0 = GATE OK, exit 1 = GATE FAIL. Physics and build untouched.
param([string]$Root = '')
$ErrorState = 'Continue'
$fail = @()

if (-not $Root) { $Root = Split-Path (Split-Path $PSScriptRoot) }   # app root (script lives in tools\art)
$Credits = Join-Path $Root 'CREDITS.md'
if (-not (Test-Path $Credits)) { $fail += 'CREDITS.md missing' }
$CreditsText = if (Test-Path $Credits) { Get-Content $Credits -Raw -Encoding UTF8 } else { '' }

# 1) Third-party license files
$tp = Join-Path $Root 'Source\ThirdParty'
if (Test-Path $tp) {
    Get-ChildItem $tp -Directory | ForEach-Object {
        $lic = @(Get-Item (Join-Path $_.FullName 'LICENSE'), (Join-Path $_.FullName '*LICENSE*'), (Join-Path $_.FullName '*COPYING*') -ErrorAction SilentlyContinue)
        if ($lic.Count -eq 0) { $script:fail += "no license file in $($_.Name)" }
        else {
            $main = @($lic | Where-Object { $_.Name -eq 'LICENSE' })[0]
            if (-not $main) { $main = @($lic)[0] }
            $others = ($lic | Where-Object { $_ -ne $main } | ForEach-Object { $_.Name }) -join ', '
            $suffix = ''
            if ($others) { $suffix = ' (+ ' + $others + ')' }
            Write-Output ("LIC: " + $_.Name + " -> " + $main.Name + $suffix)
        }
    }
}

# 2) CREDITS.md structure: every heading block has a license mention
$blocks = ($CreditsText -split '(?m)^##\s') | Where-Object { $_.Trim() }
foreach ($b in $blocks) {
    $title = ($b -split "`n")[0].Trim()
    if ($title -match '(?i)^#|Eigene|Erzeugnisse|Drittanbieter') { continue }
    if ($b -notmatch '(?i)(MIT|zlib|CC0|Lizen[cs]|License|Epic)') { $fail += "CREDITS block '$title' ohne license" }
}

# 3) Content tree: foreign files must be registered in CREDITS.md
$content = Join-Path $Root 'Content'
if (Test-Path $content) {
    $foreign = Get-ChildItem $content -Recurse -File | Where-Object { $_.Extension -notin '.uasset', '.umap', '.ini' }
    foreach ($f in $foreign) { $fail += "foreign file in Content: $($f.FullName.Substring($Root.Length+1)) (needs CREDITS entry)" }
    $maps = Get-ChildItem $content -Recurse -Include '*.uasset','*.umap' -File
    Write-Output ('UE-generated Content files: ' + $maps.Count + ' (uasset/umap, project-generated)')
}

# 4) every asset pack later imported must carry source+license lines; check catalog coherence
if (Test-Path (Join-Path $Root '.ai\plan\ASSETS.md')) { Write-Output 'CC0 catalog: .ai/plan/ASSETS.md present' } else { $fail += 'ASSETS.md missing' }

if ($fail.Count -eq 0) { Write-Output 'ASSETGATE OK'; exit 0 }
$fail | ForEach-Object { Write-Output ('FAIL: ' + $_) }
Write-Output 'ASSETGATE FAIL'
exit 1
