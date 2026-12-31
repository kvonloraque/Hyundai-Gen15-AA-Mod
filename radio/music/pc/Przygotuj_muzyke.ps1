# Przygotuj muzyke - puts music from a folder on the PC onto a USB stick, as the radio's player (HyundaiMuzyka) wants it:
#   <stick>\Muzyka\<the folder's name>\... - the same folders, MP3 files only.
#   MP3 files are copied as they are; FLAC, M4A, OGG, OPUS, WMA, WAV, AAC are converted to MP3 (ffmpeg, VBR ~245 kb/s).
#   A file already on the stick (same name and size, or converted earlier) is skipped, so it can be run again after adding music.
# Usage: Przygotuj_muzyke.bat (asks for the folder and the stick), or
#   powershell -ExecutionPolicy Bypass -File Przygotuj_muzyke.ps1 -Source "D:\Muzyka" -Stick E:
param([string]$Source, [string]$Stick, [switch]$NoPause)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
$convert = '.flac', '.m4a', '.ogg', '.opus', '.wma', '.wav', '.aac', '.ape', '.wv', '.aiff', '.aif'
$maxRel = 200      # the radio: whole path under 260 characters, \Storage Card4\Muzyka\ in front

function Say($t, $c = 'Gray') { Write-Host $t -ForegroundColor $c }
function Done($code) { if (-not $NoPause) { Read-Host 'Nacisnij Enter, aby zamknac' | Out-Null }; exit $code }

Say 'Przygotowanie muzyki dla odtwarzacza w radiu (HyundaiMuzyka)' 'Cyan'
if (-not $Source) {
  $d = New-Object System.Windows.Forms.FolderBrowserDialog
  $d.Description = 'Wybierz folder z muzyka (moze miec podfoldery: wykonawcy, albumy)'
  $d.ShowNewFolderButton = $false
  if ($d.ShowDialog() -ne 'OK') { Say 'Anulowano.'; Done 1 }
  $Source = $d.SelectedPath
}
if (-not (Test-Path -LiteralPath $Source -PathType Container)) { Say "Nie ma folderu: $Source" 'Red'; Done 1 }
$Source = (Resolve-Path -LiteralPath $Source).ProviderPath.TrimEnd('\')
$rootSegs = $Source.Split('\').Count     # paths below are cut by folder count: short (8.3) and long names may mix

if (-not $Stick) {
  $usb = @(Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=2' | Sort-Object DeviceID)
  if ($usb.Count -eq 0) { Say 'Nie widze pendrive''a. Wloz pendrive i uruchom ponownie.' 'Red'; Done 1 }
  if ($usb.Count -eq 1) { $Stick = $usb[0].DeviceID }
  else {
    Say 'Pendrive''y:'
    for ($i = 0; $i -lt $usb.Count; $i++) { Say ("  {0}. {1} {2}  wolne {3:N1} GB" -f ($i + 1), $usb[$i].DeviceID, $usb[$i].VolumeName, ($usb[$i].FreeSpace / 1GB)) }
    $k = Read-Host 'Numer pendrive''a'
    if ($k -notmatch '^\d+$' -or [int]$k -lt 1 -or [int]$k -gt $usb.Count) { Say 'Anulowano.'; Done 1 }
    $Stick = $usb[[int]$k - 1].DeviceID
  }
}
$Stick = $Stick.TrimEnd('\', ':') + ':'
if (-not (Test-Path "$Stick\")) { Say "Nie ma dysku $Stick" 'Red'; Done 1 }
if ($Source.StartsWith("$Stick\", 'OrdinalIgnoreCase')) { Say 'Folder z muzyka jest na tym samym pendrivie - wybierz folder na komputerze.' 'Red'; Done 1 }

$ffmpeg = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source
if (-not $ffmpeg -and (Test-Path "$PSScriptRoot\ffmpeg.exe")) { $ffmpeg = "$PSScriptRoot\ffmpeg.exe" }

$target = Join-Path "$Stick\Muzyka" (Split-Path $Source -Leaf)
Say "Z:   $Source"
Say "Do:  $target"
$files = @(Get-ChildItem -LiteralPath $Source -Recurse -File | Where-Object { $_.Extension -ieq '.mp3' -or $convert -contains $_.Extension.ToLower() })
if ($files.Count -eq 0) { Say 'W tym folderze nie ma plikow muzycznych.' 'Red'; Done 1 }
$needConv = @($files | Where-Object { $_.Extension -ine '.mp3' }).Count
if ($needConv -and -not $ffmpeg) {
  Say "$needConv plikow trzeba zamienic na MP3, a nie ma programu ffmpeg." 'Yellow'
  Say '  Zainstaluj go (w PowerShell: winget install Gyan.FFmpeg) albo poloz ffmpeg.exe obok tego skryptu.' 'Yellow'
  Say '  Teraz skopiuje tylko pliki MP3.' 'Yellow'
}

function Short-Rel($rel) {
  if ($rel.Length -le $maxRel) { return $rel }
  $parts = $rel.Split('\'); $ext = [IO.Path]::GetExtension($rel)
  for ($i = 0; $i -lt $parts.Count; $i++) { if ($parts[$i].Length -gt 40) { $parts[$i] = $parts[$i].Substring(0, 37) + $(if ($i -eq $parts.Count - 1) { $ext } else { '' }) } }
  return ($parts -join '\')
}

$copied = 0; $conv = 0; $skipped = 0; $failed = 0; $n = 0; $mb = 0
foreach ($f in $files) {
  $n++
  $rel = ($f.FullName.Split('\') | Select-Object -Skip $rootSegs) -join '\'
  $isMp3 = $f.Extension -ieq '.mp3'
  if (-not $isMp3) { if (-not $ffmpeg) { $skipped++; continue }; $rel = [IO.Path]::ChangeExtension($rel, '.mp3') }
  $rel = Short-Rel $rel
  $dst = Join-Path $target $rel
  Write-Progress -Activity 'Przygotowanie muzyki' -Status $rel -PercentComplete ([int](100 * $n / $files.Count))
  if (Test-Path -LiteralPath $dst) {
    if (-not $isMp3 -or (Get-Item -LiteralPath $dst).Length -eq $f.Length) { $skipped++; continue }
  }
  $free = (Get-PSDrive $Stick.TrimEnd(':')).Free
  if ($free -lt $f.Length + 20MB) { Say 'Pendrive jest pelny - przerywam.' 'Red'; break }
  New-Item -ItemType Directory -Force -Path (Split-Path $dst) | Out-Null
  try {
    if ($isMp3) { Copy-Item -LiteralPath $f.FullName -Destination $dst -Force; $copied++ }
    else {
      $tmp = "$dst.tmp.mp3"
      & $ffmpeg -v error -y -i $f.FullName -map 0:a:0 -map_metadata 0 -c:a libmp3lame -q:a 0 -id3v2_version 3 -write_xing 1 $tmp
      if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $tmp)) { throw "ffmpeg: $LASTEXITCODE" }
      Move-Item -LiteralPath $tmp -Destination $dst -Force; $conv++
    }
    $mb += (Get-Item -LiteralPath $dst).Length / 1MB
  } catch { $failed++; Say "  Blad: $rel ($($_.Exception.Message))" 'Yellow'; Remove-Item -LiteralPath "$dst.tmp.mp3" -ErrorAction SilentlyContinue }
}
Write-Progress -Activity 'Przygotowanie muzyki' -Completed
Say ''
Say ("Gotowe: skopiowano {0}, zamieniono na MP3 {1}, juz bylo {2}, bledy {3}. Nowe pliki: {4:N0} MB." -f $copied, $conv, $skipped, $failed, $mb) 'Green'
$all = (Get-ChildItem -LiteralPath "$Stick\Muzyka" -Recurse -File -Filter *.mp3 | Measure-Object Length -Sum)
Say ("Na pendrivie w Muzyka: {0} plikow MP3, {1:N2} GB." -f $all.Count, ($all.Sum / 1GB))
Say 'W radiu: MAP - Menu - Muzyka - "Kopiuj nowa muzyke z pendrive''a na karte".'
Done $(if ($failed) { 2 } else { 0 })
