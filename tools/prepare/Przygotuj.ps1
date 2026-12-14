<#
 Writes this package to the USB stick together with the head unit certificate and key supplied by the user.
 Double-click Przygotuj.bat. Without windows: Przygotuj.ps1 -Certificate <file[,file]> -Target <folder>
 Windows PowerShell 5.1 or newer. Nothing is sent anywhere. The certificate and key are not ours, so they are neither
 included nor downloaded by this script: it opens the page of the open-source project aasdk in the browser, the user
 downloads the file there, and the script only waits for it to appear in the Downloads folder.
#>
param([string[]]$Certificate = @(), [string]$Target = '')
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$files = Join-Path $here 'pliki'
$gui = -not ($Certificate -and $Target)
if ($gui) { Add-Type -AssemblyName System.Windows.Forms, System.Drawing; [Windows.Forms.Application]::EnableVisualStyles() }

function Say([string]$text, [string]$buttons = 'OK', [string]$icon = 'Information') {
    if ($gui) { return [string][Windows.Forms.MessageBox]::Show($text, 'Android Auto - przygotowanie pendrive', $buttons, $icon) }
    Write-Host $text; return 'Yes'
}
function Stop-Here([string]$text) { [void](Say $text 'OK' 'Error'); exit 1 }

$page = 'https://github.com/f1xpl/aasdk/blob/master/src/Messenger/Cryptor.cpp'
function Get-Downloads { try { return (New-Object -ComObject Shell.Application).Namespace('shell:Downloads').Self.Path } catch { return (Join-Path $env:USERPROFILE 'Downloads') } }
# A finished, readable download that holds both parts, newer than $since (or $null).
function Find-KeyFile([string]$folder, [datetime]$since) {
    foreach ($f in @(Get-ChildItem -LiteralPath $folder -File -Filter 'Cryptor*' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)) {
        if ($f.Extension -in '.crdownload', '.part', '.tmp' -or $f.Length -gt 1MB -or ($f.LastWriteTime -lt $since -and $f.CreationTime -lt $since)) { continue }
        try { $t = [IO.File]::ReadAllText($f.FullName) } catch { continue }
        if ($t -match '-----BEGIN CERTIFICATE-----' -and $t -match '-----BEGIN [A-Z ]*PRIVATE KEY-----') { return $f.FullName }
    }
    return $null
}
# Window with three steps; returns the file(s), or an empty list when the user gives up.
function Get-KeyFiles([string]$folder, [scriptblock]$open) {
    $script:found = @(); $script:from = [datetime]::MaxValue
    $w = New-Object Windows.Forms.Form; $w.Text = 'Krok 1 z 2: plik z certyfikatem'; $w.ClientSize = New-Object Drawing.Size(620, 330); $w.StartPosition = 'CenterScreen'; $w.FormBorderStyle = 'FixedDialog'; $w.MaximizeBox = $false
    $l = New-Object Windows.Forms.Label; $l.SetBounds(20, 15, 580, 175); $l.Font = New-Object Drawing.Font('Segoe UI', 10)
    $l.Text = "Android Auto połączy się z radiem tylko wtedy, gdy radio przedstawi certyfikat. Nie możemy go dołączyć, bo nie należy do nas. " +
        "Jest w publicznym kodzie projektu aasdk (plik Cryptor.cpp). To, czy możesz go użyć, oceniasz sam.`r`n`r`n" +
        "1. Kliknij `"Otwórz stronę projektu`".`r`n2. Na stronie, nad kodem po prawej, kliknij ikonę strzałki w dół (Download raw file).`r`n3. Nic więcej: to okno samo znajdzie plik w folderze Pobrane."
    $st = New-Object Windows.Forms.Label; $st.SetBounds(20, 195, 580, 50); $st.Font = New-Object Drawing.Font('Segoe UI', 10, [Drawing.FontStyle]::Bold); $st.Text = ''
    $b1 = New-Object Windows.Forms.Button; $b1.Text = 'Otwórz stronę projektu'; $b1.SetBounds(20, 260, 210, 45)
    $b2 = New-Object Windows.Forms.Button; $b2.Text = 'Mam już plik, wskażę go'; $b2.SetBounds(240, 260, 210, 45)
    $b3 = New-Object Windows.Forms.Button; $b3.Text = 'Anuluj'; $b3.SetBounds(460, 260, 140, 45)
    $t = New-Object Windows.Forms.Timer; $t.Interval = 1000
    $b1.Add_Click({ $script:from = (Get-Date).AddSeconds(-2); $st.Text = 'Czekam na plik Cryptor.cpp w folderze Pobrane...'; & $open; $t.Start() })
    $t.Add_Tick({ $f = Find-KeyFile $folder $script:from; if ($f) { $t.Stop(); $script:found = @($f); $w.Close() } })
    $b2.Add_Click({ $d = New-Object Windows.Forms.OpenFileDialog; $d.Title = 'Wskaż plik Cryptor.cpp albo certyfikat i klucz (można zaznaczyć dwa pliki)'; $d.Multiselect = $true; $d.Filter = 'Wszystkie pliki|*.*'; $d.InitialDirectory = $folder
            if ($d.ShowDialog($w) -eq 'OK') { $t.Stop(); $script:found = @($d.FileNames); $w.Close() } })
    $b3.Add_Click({ $t.Stop(); $w.Close() })
    $w.Controls.AddRange(@($l, $st, $b1, $b2, $b3)); if ($script:testHook) { & $script:testHook $w $b1 $b2 $b3 }
    [void]$w.ShowDialog(); $t.Dispose(); $w.Dispose()
    return $script:found
}
function Get-Sum([string]$file) { $h = [Security.Cryptography.SHA256]::Create(); try { return [BitConverter]::ToString($h.ComputeHash([IO.File]::ReadAllBytes($file))) } finally { $h.Dispose() } }
# The stick: FAT32 and room for the package. One candidate is offered by name, otherwise the user points at it.
function Get-Sticks { @(Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=2' -ErrorAction SilentlyContinue | Where-Object { $_.FileSystem -eq 'FAT32' -and $_.FreeSpace -gt 50MB }) }

# PEM (also pasted inside source code, with quotes and \n) or DER.
function Read-Pem([string[]]$paths) {
    $cert = $null; $key = $null
    foreach ($p in $paths) {
        $b = [IO.File]::ReadAllBytes($p); $t = [Text.Encoding]::ASCII.GetString($b)
        if ($t.Contains('-----BEGIN')) {
            foreach ($m in [regex]::Matches($t, '-----BEGIN ([A-Z ]+)-----(.*?)-----END \1-----', 'Singleline')) {
                $body = ($m.Groups[2].Value -replace '\\\r?\n', '' -replace '\\[nr]', '') -replace '[^A-Za-z0-9+/=]', ''
                $der = [Convert]::FromBase64String($body)
                if ($m.Groups[1].Value -eq 'CERTIFICATE') { if (-not $cert) { $cert = $der } } elseif ($m.Groups[1].Value -match 'PRIVATE KEY$' -and -not $key) { $key = $der }
            }
        }
        elseif ($b.Length -gt 100 -and $b[0] -eq 0x30) {
            try { [void](New-Object Security.Cryptography.X509Certificates.X509Certificate2 (, $b)); $cert = $b } catch { $key = $b }
        }
    }
    if (-not $cert -or -not $key) { Stop-Here 'Wybrane pliki nie zawierają pary: certyfikat i klucz prywatny (PEM albo DER).' }
    $c = New-Object Security.Cryptography.X509Certificates.X509Certificate2 (, $cert)
    $mod = [BitConverter]::ToString($c.PublicKey.EncodedKeyValue.RawData, 12, 64)          # part of the RSA modulus: must occur in the key
    if (-not [BitConverter]::ToString($key).Contains($mod)) { Stop-Here 'Klucz prywatny nie pasuje do certyfikatu.' }
    if ($c.NotAfter -lt (Get-Date)) { Stop-Here "Certyfikat stracił ważność: $($c.NotAfter)" }
    if ($cert.Length -gt 4096 -or $key.Length -gt 4096) { Stop-Here 'Certyfikat lub klucz jest za duży.' }
    return @{ cert = $cert; key = $key }
}

try {
    $folder = @(Get-ChildItem -LiteralPath $files -Directory -Filter 'Hyundai1*')
    if ($folder.Count -ne 1) { Stop-Here 'Paczka jest niekompletna (brak folderu pliki\Hyundai1xx). Rozpakuj cały ZIP i spróbuj ponownie.' }

    if ($gui) {
        $r = Say ("WERSJA EKSPERYMENTALNA - używasz jej na własną odpowiedzialność.`r`nDziała tylko z radiem GEN15 (LG) z wersją 8.2.6 lub 8.2.7. Sprawdzona na jednym aucie: Hyundai i40 z 2013 r., wersja 8.2.6.`r`n" +
            "Autor nie odpowiada za uszkodzenia radia ani za działanie na innym sprzęcie.`r`n`r`nBędą potrzebne:`r`n" +
            "1. internet (pobranie jednego pliku, program poprowadzi)`r`n2. pendrive FAT32 (włóż go teraz)`r`n`r`nPliki na pendrivie zostaną. Kontynuować?") 'YesNo' 'Warning'
        if ($r -ne 'Yes') { exit 0 }
    }
    if ($gui) {
        $Certificate = @(Get-KeyFiles (Get-Downloads) { Start-Process $page }); if (-not $Certificate.Count) { exit 0 }
    }
    $hu = Read-Pem $Certificate

    if ($gui) {
        $sticks = @(Get-Sticks)
        if ($sticks.Count -eq 1) {
            $r = Say "Krok 2 z 2: pendrive`r`n`r`nZapisac na pendrivie $($sticks[0].DeviceID) $($sticks[0].VolumeName)?`r`nPowstanie na nim folder AndroidAuto. Inne pliki zostaną.`r`n`r`nTak = zapisz, Nie = wskażę inny, Anuluj = koniec" 'YesNoCancel' 'Question'
            if ($r -eq 'Cancel') { exit 0 }; if ($r -eq 'Yes') { $Target = "$($sticks[0].DeviceID)\" }
        }
        if (-not $Target) {
            $b = New-Object Windows.Forms.FolderBrowserDialog; $b.Description = 'Krok 2 z 2: wskaż pendrive (powstanie na nim folder AndroidAuto)'
            if ($b.ShowDialog() -ne 'OK') { exit 0 }; $Target = $b.SelectedPath
        }
    }
    $dst = Join-Path $Target 'AndroidAuto'
    if (Test-Path -LiteralPath $dst) {
        $old = "$dst-" + (Get-Date -Format 'yyyyMMdd-HHmmss'); Rename-Item -LiteralPath $dst (Split-Path $old -Leaf); Write-Host "Poprzedni folder został jako $old"
    }
    Write-Host 'Kopiuję na pendrive...'
    Copy-Item -LiteralPath $files $dst -Recurse
    $aa = Join-Path $dst $folder[0].Name
    [IO.File]::WriteAllBytes((Join-Path $aa 'hu_cert.der'), $hu.cert); [IO.File]::WriteAllBytes((Join-Path $aa 'hu_key.der'), $hu.key)

    foreach ($f in Get-ChildItem -LiteralPath $files -Recurse -File) {
        $c = $f.FullName.Replace($files, $dst); if ((Get-Sum $f.FullName) -ne (Get-Sum $c)) { Stop-Here "Błąd zapisu na pendrive: $c" }
    }
    [void](Say ("Gotowe: $dst`r`n`r`nWysuń bezpiecznie pendrive. Dalej według instrukcji: telefon (plik APK jest w tym folderze), potem auto.`r`n`r`n" +
        'Nie udostępniaj tego folderu: jest w nim certyfikat z kluczem.'))
}
catch { Stop-Here "Nie udało się: $($_.Exception.Message)" }
