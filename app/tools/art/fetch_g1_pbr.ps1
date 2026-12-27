# fetch_g1_pbr.ps1 - G1b: CC0-PBR-Texturen (ambientCG, 2K-JPG) herunterladen.
# Idempotent: vorhandene Zips (>100 KB) werden wiederverwendet, JPGs werden
# jedes Mal aus dem Zip extrahiert und nach out\g1_pbr\ kopiert.
# Nur PowerShell-/.NET-Stdlib (Invoke-WebRequest, System.IO.Compression).
# Keine Fremd-Abhaengigkeiten. Eigene Default-Texturen T_White / T_FlatNormal
# werden als 4x4-RGB-PNG mit einem eigenen PNG-Writer erzeugt.
$ErrorActionPreference = 'Stop'

$OutDir = Join-Path (Join-Path $PSScriptRoot 'out') 'g1_pbr'
$ZipDir = Join-Path $OutDir '_zips'
$ExtractRoot = Join-Path $OutDir '_extract'
New-Item -ItemType Directory -Force -Path $ZipDir, $OutDir | Out-Null

# Id -> Zip-Datei (ambientCG Download-URL), Prefix im Zip, Prefix fuer die Kopie.
$Assets = @(
    @{ Id = 'Grass002';         Url = 'https://ambientcg.com/get?file=Grass002_2K-JPG.zip';          ZipName = 'Grass002_2K-JPG.zip';          OutPrefix = 'Grass002' },
    @{ Id = 'Metal032';         Url = 'https://ambientcg.com/get?file=Metal032_2K-JPG.zip';         ZipName = 'Metal032_2K-JPG.zip';         OutPrefix = 'Metal006' },
    @{ Id = 'Concrete037';      Url = 'https://ambientcg.com/get?file=Concrete037_2K-JPG.zip';      ZipName = 'Concrete037_2K-JPG.zip';      OutPrefix = 'Concrete037' }
)
$Kinds = @('Color', 'NormalGL', 'Roughness')

function Write-UInt32BE([System.IO.Stream] $Stream, [long] $Value) {
    $Stream.WriteByte([byte](($Value -shr 24) -band 0xFF))
    $Stream.WriteByte([byte](($Value -shr 16) -band 0xFF))
    $Stream.WriteByte([byte](($Value -shr 8) -band 0xFF))
    $Stream.WriteByte([byte]($Value -band 0xFF))
}

function Get-Crc32([byte[]] $Bytes) {
    # CRC-32 (IEEE, bitweise, long-Rechnung). Nur wenige Bytes -> keine
    # Zwischentabelle noetig. 0xEDB88320 als Dezimal (Hex wird in
    # PowerShell als signierter int gelesen).
    $crc = [long]4294967295
    foreach ($b in $Bytes) {
        $crc = $crc -bxor [long]$b
        for ($k = 0; $k -lt 8; $k++) {
            if (($crc -band 1) -ne 0) { $crc = ([long]3988292384 -bxor ($crc -shr 1)) } else { $crc = $crc -shr 1 }
        }
    }
    return [long]($crc -bxor [long]4294967295)
}

function Get-Adler32([byte[]] $Bytes) {
    # Adler-32: Modulo 65521 (Primzahl), nicht 0xFFFF-Maske.
    $a = [int]1; $b = [int]0
    foreach ($byte in $Bytes) {
        $a = ([int]$a + [int]$byte) % 65521
        $b = ([int]$b + $a) % 65521
    }
    return [long](([long]$b -shl 16) -bor [long]$a)
}

function Write-PngChunk([System.IO.Stream] $Stream, [string] $Type, [byte[]] $Data) {
    Write-UInt32BE $Stream $Data.Length
    $typeBytes = [System.Text.Encoding]::ASCII.GetBytes($Type)
    $Stream.Write($typeBytes, 0, $typeBytes.Length)
    if ($Data.Length -gt 0) { $Stream.Write($Data, 0, $Data.Length) }
    $crcData = New-Object 'System.Collections.Generic.List[byte]'
    foreach ($t in $typeBytes) { $crcData.Add($t) }
    foreach ($d in $Data) { $crcData.Add($d) }
    Write-UInt32BE $Stream ([long](Get-Crc32 $crcData.ToArray()))
}

function Write-PngRgb([string] $Path, [byte[][]] $Rows) {
    # Rows: Zeilen von oben, jede Zeile ein byte[] mit RGB-Tripeln (ColorType 2).
    $h = $Rows.Count; $w = $Rows[0].Length / 3
    $raw = New-Object 'System.Collections.Generic.List[byte]'
    foreach ($row in $Rows) {
        $raw.Add(0) # Filter 0 pro Zeile
        foreach ($b in $row) { $raw.Add($b) }
    }
    $rawBytes = $raw.ToArray()
    # Raw-DEFLATE (DeflateStream) in zlib-Wrapper packen: 78 01 + deflate + Adler32.
    $deflateMs = New-Object System.IO.MemoryStream
    $deflateStream = New-Object System.IO.Compression.DeflateStream($deflateMs, [System.IO.Compression.CompressionLevel]::Optimal)
    $deflateStream.Write($rawBytes, 0, $rawBytes.Length)
    $deflateStream.Dispose()
    $zlib = New-Object 'System.Collections.Generic.List[byte]'
    $zlib.Add(0x78); $zlib.Add(0x01)
    foreach ($b in $deflateMs.ToArray()) { $zlib.Add($b) }
    $adler = Get-Adler32 $rawBytes
    $zlib.Add([byte](($adler -shr 24) -band 0xFF)); $zlib.Add([byte](($adler -shr 16) -band 0xFF))
    $zlib.Add([byte](($adler -shr 8) -band 0xFF));  $zlib.Add([byte]($adler -band 0xFF))
    $ms = New-Object System.IO.MemoryStream
    $ms.Write([byte[]]@(0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A), 0, 8)
    $ihdr = New-Object 'System.Collections.Generic.List[byte]'
    foreach ($v in @($w, $h)) { $ihdr.Add([byte](($v -shr 24) -band 0xFF)); $ihdr.Add([byte](($v -shr 16) -band 0xFF)); $ihdr.Add([byte](($v -shr 8) -band 0xFF)); $ihdr.Add([byte]($v -band 0xFF)) }
    $ihdr.Add(8); $ihdr.Add(2); $ihdr.Add(0); $ihdr.Add(0); $ihdr.Add(0)
    Write-PngChunk $ms 'IHDR' $ihdr.ToArray()
    Write-PngChunk $ms 'IDAT' $zlib.ToArray()
    Write-PngChunk $ms 'IEND' ([byte[]]@())
    [System.IO.File]::WriteAllBytes($Path, $ms.ToArray())
    $ms.Dispose()
}

foreach ($asset in $Assets) {
    $zipPath = Join-Path $ZipDir $asset.ZipName
    if ((Test-Path $zipPath) -and ((Get-Item $zipPath).Length -gt 100KB)) {
        Write-Output "G1b: Zip wiederverwendet: $zipPath ($((Get-Item $zipPath).Length) Bytes)"
    } else {
        if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
        Write-Output "G1b: Lade $($asset.Url)"
        Invoke-WebRequest -Uri $asset.Url -OutFile $zipPath -UseBasicParsing
    }
    if ((Get-Item $zipPath).Length -le 100KB) { throw "G1b: Zip zu klein oder Download unvollstaendig: $zipPath" }
    $extractDir = Join-Path $ExtractRoot $asset.Id
    if (Test-Path $extractDir) { Remove-Item $extractDir -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $extractDir | Out-Null
    Expand-Archive -Path $zipPath -DestinationPath $extractDir -Force
    $found = Get-ChildItem $extractDir -Recurse -File -Include '*.jpg', '*.jpeg'
    Write-Output "G1b: $($asset.Id) entpackt: $($found.Count) JPG-Dateien im Zip"
    foreach ($kind in $Kinds) {
        $candidates = @($found | Where-Object { $_.Name -like "*_$kind.jpg" -and $_.Name -like "$($asset.Id)*" })
        if ($candidates.Count -eq 0) {
            $candidates = @($found | Where-Object { $_.Name -like "*$kind*" -and $_.Name -like "*$($asset.Id)*" })
        }
        if ($candidates.Count -eq 0) {
            $names = ($found | ForEach-Object { $_.Name }) -join ', '
            throw "G1b: Kein *_${kind}.jpg fuer $($asset.Id) im Zip (gefunden: $names)"
        }
        $dest = Join-Path $OutDir "$($asset.OutPrefix)_$kind.jpg"
        Copy-Item $candidates[0].FullName $dest -Force
        Write-Output "G1b: $($candidates[0].Name) -> $dest ($((Get-Item $dest).Length) Bytes)"
    }
    Remove-Item $extractDir -Recurse -Force
}

# Default-Texturen (4x4): Weiss (255,255,255) und flache Normale (128,128,255).
$whiteRow = [byte[]](255,255,255, 255,255,255, 255,255,255, 255,255,255)
$flatRow  = [byte[]](128,128,255, 128,128,255, 128,128,255, 128,128,255)
$whitePath = Join-Path $OutDir 'T_White.png'
$flatPath  = Join-Path $OutDir 'T_FlatNormal.png'
Write-PngRgb $whitePath @($whiteRow, $whiteRow, $whiteRow, $whiteRow)
Write-PngRgb $flatPath  @($flatRow,  $flatRow,  $flatRow,  $flatRow)
Write-Output "G1b: Default-Texturen erzeugt: $whitePath, $flatPath"

# Abschlussliste + Groessenpruefung der 9 PBR-JPGs.
Write-Output 'G1b: Ergebnis tools\art\out\g1_pbr\:'
Get-ChildItem $OutDir -File | Sort-Object Name | ForEach-Object {
    Write-Output ("  {0}  {1} Bytes" -f $_.Name, $_.Length)
    if ($_.Extension -ieq '.jpg' -and $_.Length -le 100KB) { throw "G1b: JPG zu klein (<=100 KB): $($_.FullName)" }
}
Write-Output 'G1b: fetch OK (9 PBR-JPGs + T_White/T_FlatNormal)'
