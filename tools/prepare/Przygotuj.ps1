<#
 Writes this package to the USB stick together with the head unit certificate and key supplied by the user.
 Double-click Przygotuj.bat. Without windows: Przygotuj.ps1 -Certificate <file[,file]> -Target <folder>
 Texts: Polish on a Polish Windows, otherwise English (-Language pl|en). Windows PowerShell 5.1 or newer. Nothing is sent anywhere. The certificate and key are not ours, so they are neither
 included nor downloaded by this script: it opens the page of the open-source project aasdk in the browser, the user
 downloads the file there, and the script only waits for it to appear in the Downloads folder.
#>
param([string[]]$Certificate = @(), [string]$Target = '', [string]$Language = (Get-UICulture).TwoLetterISOLanguageName)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$files = Join-Path $here 'pliki'
$gui = -not ($Certificate -and $Target)
if ($gui) { Add-Type -AssemblyName System.Windows.Forms, System.Drawing; [Windows.Forms.Application]::EnableVisualStyles() }

function T([string]$pl, [string]$en) { if ($Language -eq 'pl') { $pl } else { $en } }
function Say([string]$text, [string]$buttons = 'OK', [string]$icon = 'Information') {
    if ($gui) { return [string][Windows.Forms.MessageBox]::Show($text, (T 'Android Auto i CarPlay - przygotowanie pendrive' 'Android Auto and CarPlay - prepare the USB stick'), $buttons, $icon) }
    Write-Host $text; return 'Yes'
}
function Stop-Here([string]$text) { [void](Say $text 'OK' 'Error'); exit 1 }
if (-not (Test-Path -LiteralPath $files -PathType Container)) { Stop-Here (T "Obok tego programu nie ma folderu pliki: to kod źródłowy albo niepełna paczka.`r`n`r`nPobierz AndroidAuto-i40-v...zip (nie `"Source code`" i nie `"Download ZIP`") ze strony:`r`nhttps://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest`r`n`r`nRozpakuj cały ZIP i uruchom Przygotuj.bat z rozpakowanego folderu." "The folder pliki is missing next to this program: this is the source code or an incomplete package.`r`n`r`nDownload AndroidAuto-i40-v...zip (not `"Source code`" and not `"Download ZIP`") from:`r`nhttps://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest`r`n`r`nUnpack the whole ZIP and run Przygotuj.bat from the unpacked folder.") }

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
    $w = New-Object Windows.Forms.Form; $w.Text = (T 'Krok 1 z 2: plik z certyfikatem' 'Step 1 of 2: the certificate file'); $w.ClientSize = New-Object Drawing.Size(620, 330); $w.StartPosition = 'CenterScreen'; $w.FormBorderStyle = 'FixedDialog'; $w.MaximizeBox = $false
    $l = New-Object Windows.Forms.Label; $l.SetBounds(20, 15, 580, 175); $l.Font = New-Object Drawing.Font('Segoe UI', 10)
    $l.Text = T ("Android Auto połączy się z radiem tylko wtedy, gdy radio przedstawi certyfikat. Nie możemy go dołączyć, bo nie należy do nas. " +
        "Jest w publicznym kodzie projektu aasdk (plik Cryptor.cpp). To, czy możesz go użyć, oceniasz sam.`r`n`r`n" +
        "1. Kliknij `"Otwórz stronę projektu`".`r`n2. Na stronie, nad kodem po prawej, kliknij ikonę strzałki w dół (Download raw file).`r`n3. Nic więcej: to okno samo znajdzie plik w folderze Pobrane.") `
        ("Android Auto only connects to a radio that presents a certificate. We can not include it because it is not ours. " +
        "It is part of the public source code of the aasdk project (file Cryptor.cpp). Whether you may use it is for you to judge.`r`n`r`n" +
        "1. Click `"Open the project page`".`r`n2. On the page, above the code on the right, click the down arrow (Download raw file).`r`n3. That is all: this window finds the file in Downloads by itself.")
    $st = New-Object Windows.Forms.Label; $st.SetBounds(20, 195, 580, 50); $st.Font = New-Object Drawing.Font('Segoe UI', 10, [Drawing.FontStyle]::Bold); $st.Text = ''
    $b1 = New-Object Windows.Forms.Button; $b1.Text = (T 'Otwórz stronę projektu' 'Open the project page'); $b1.SetBounds(20, 260, 210, 45)
    $b2 = New-Object Windows.Forms.Button; $b2.Text = (T 'Mam już plik, wskażę go' 'I already have the file'); $b2.SetBounds(240, 260, 210, 45)
    $b3 = New-Object Windows.Forms.Button; $b3.Text = (T 'Anuluj' 'Cancel'); $b3.SetBounds(460, 260, 140, 45)
    $t = New-Object Windows.Forms.Timer; $t.Interval = 1000
    $b1.Add_Click({ $script:from = (Get-Date).AddSeconds(-2); $st.Text = (T 'Czekam na plik Cryptor.cpp w folderze Pobrane...' 'Waiting for Cryptor.cpp in the Downloads folder...'); & $open; $t.Start() })
    $t.Add_Tick({ $f = Find-KeyFile $folder $script:from; if ($f) { $t.Stop(); $script:found = @($f); $w.Close() } })
    $b2.Add_Click({ $d = New-Object Windows.Forms.OpenFileDialog; $d.Title = (T 'Wskaż plik Cryptor.cpp albo certyfikat i klucz (można zaznaczyć dwa pliki)' 'Choose Cryptor.cpp, or the certificate and the key (two files can be selected)'); $d.Multiselect = $true; $d.Filter = (T 'Wszystkie pliki|*.*' 'All files|*.*'); $d.InitialDirectory = $folder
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
    if (-not $cert -or -not $key) { Stop-Here (T 'Wybrane pliki nie zawierają pary: certyfikat i klucz prywatny (PEM albo DER).' 'The chosen files do not contain a certificate and its private key (PEM or DER).') }
    $c = New-Object Security.Cryptography.X509Certificates.X509Certificate2 (, $cert)
    $mod = [BitConverter]::ToString($c.PublicKey.EncodedKeyValue.RawData, 12, 64)          # part of the RSA modulus: must occur in the key
    if (-not [BitConverter]::ToString($key).Contains($mod)) { Stop-Here (T 'Klucz prywatny nie pasuje do certyfikatu.' 'The private key does not belong to the certificate.') }
    if ($c.NotAfter -lt (Get-Date)) { Stop-Here (T "Certyfikat stracił ważność: $($c.NotAfter)" "The certificate has expired: $($c.NotAfter)") }
    if ($cert.Length -gt 4096 -or $key.Length -gt 4096) { Stop-Here (T 'Certyfikat lub klucz jest za duży.' 'The certificate or the key is too large.') }
    return @{ cert = $cert; key = $key }
}

try {
    $folder = @(Get-ChildItem -LiteralPath $files -Directory -Filter 'Hyundai1*')
    if ($folder.Count -ne 1) { Stop-Here (T 'Paczka jest niekompletna (brak folderu pliki\Hyundai1xx). Rozpakuj cały ZIP i spróbuj ponownie.' 'The package is incomplete (folder pliki\Hyundai1xx is missing). Unpack the whole ZIP and try again.') }

    if ($gui) {
        $r = Say (T ("WERSJA EKSPERYMENTALNA - używasz jej na własną odpowiedzialność.`r`nDla radia GEN15 (LG), np. wersja systemu 8.2.5, 8.2.6, 8.2.7 (instalator sam sprawdzi zgodność). Autor sprawdził ją na jednym aucie: Hyundai i40 z 2013 r., wersja systemu 8.2.6.`r`n" +
            "Autor nie odpowiada za uszkodzenia radia ani za działanie na innym sprzęcie.`r`n`r`nBędą potrzebne:`r`n" +
            "1. internet (pobranie jednego pliku, program poprowadzi)`r`n2. pendrive FAT32 (włóż go teraz)`r`n`r`nPliki na pendrivie zostaną. Kontynuować?") `
            ("EXPERIMENTAL - use it at your own risk.`r`nFor the GEN15 (LG) radio, e.g. system version 8.2.5, 8.2.6, 8.2.7 (the installer checks compatibility itself). Tested by the author on one car: a 2013 Hyundai i40, system version 8.2.6.`r`n" +
            "The author is not liable for damage to the radio or for its work on other hardware.`r`n`r`nYou will need:`r`n" +
            "1. internet (one file, the program guides you)`r`n2. a FAT32 USB stick (plug it in now)`r`n`r`nFiles already on the stick stay. Continue?")) 'YesNo' 'Warning'
        if ($r -ne 'Yes') { exit 0 }
    }
    if ($gui) {
        $Certificate = @(Get-KeyFiles (Get-Downloads) { Start-Process $page }); if (-not $Certificate.Count) { exit 0 }
    }
    $hu = Read-Pem $Certificate

    if ($gui) {
        $sticks = @(Get-Sticks)
        if ($sticks.Count -eq 1) {
            $r = Say (T "Krok 2 z 2: pendrive`r`n`r`nZapisać na pendrivie $($sticks[0].DeviceID) $($sticks[0].VolumeName)?`r`nPowstanie na nim folder AndroidAuto. Inne pliki zostaną.`r`n`r`nTak = zapisz, Nie = wskażę inny, Anuluj = koniec" "Step 2 of 2: USB stick`r`n`r`nWrite to $($sticks[0].DeviceID) $($sticks[0].VolumeName)?`r`nThe folder AndroidAuto will be created on it. Other files stay.`r`n`r`nYes = write, No = choose another, Cancel = quit") 'YesNoCancel' 'Question'
            if ($r -eq 'Cancel') { exit 0 }; if ($r -eq 'Yes') { $Target = "$($sticks[0].DeviceID)\" }
        }
        if (-not $Target) {
            $b = New-Object Windows.Forms.FolderBrowserDialog; $b.Description = (T 'Krok 2 z 2: wskaż pendrive (powstanie na nim folder AndroidAuto)' 'Step 2 of 2: choose the USB stick (the folder AndroidAuto will be created on it)')
            if ($b.ShowDialog() -ne 'OK') { exit 0 }; $Target = $b.SelectedPath
        }
    }
    $dst = Join-Path $Target 'AndroidAuto'
    if (Test-Path -LiteralPath $dst) {
        $old = "$dst-" + (Get-Date -Format 'yyyyMMdd-HHmmss'); Rename-Item -LiteralPath $dst (Split-Path $old -Leaf); Write-Host (T "Poprzedni folder został jako $old" "The previous folder was kept as $old")
    }
    Write-Host (T 'Kopiuję na pendrive...' 'Copying to the stick...')
    Copy-Item -LiteralPath $files $dst -Recurse
    $aa = Join-Path $dst $folder[0].Name
    [IO.File]::WriteAllBytes((Join-Path $aa 'hu_cert.der'), $hu.cert); [IO.File]::WriteAllBytes((Join-Path $aa 'hu_key.der'), $hu.key)

    if ($Language -ne 'pl') { [IO.File]::WriteAllText((Join-Path $dst 'ENGLISH.txt'), 'The programs on the radio speak English while this file is here.') }

    foreach ($f in Get-ChildItem -LiteralPath $files -Recurse -File) {
        $c = $f.FullName.Replace($files, $dst); if ((Get-Sum $f.FullName) -ne (Get-Sum $c)) { Stop-Here (T "Błąd zapisu na pendrive: $c" "Write error on the stick: $c") }
    }
    [void](Say (T ("Gotowe: $dst`r`n`r`nTeraz WYSUŃ pendrive w Windows, zanim go wyjmiesz. Dalej według instrukcji: w aucie, w Windows CE, uruchom AndroidAuto\NavInstall.exe. W telefonie nie trzeba nic instalować.`r`n`r`n" +
        'Nie udostępniaj tego folderu: jest w nim certyfikat z kluczem.') `
        ("Done: $dst`r`n`r`nNow EJECT the stick in Windows before you pull it out. Then follow the guide: in the car, in Windows CE, run AndroidAuto\NavInstall.exe. Nothing has to be installed on the phone.`r`n`r`n" +
        'Do not share this folder: it contains the certificate with its key.')))
}
catch { Stop-Here (T "Nie udało się: $($_.Exception.Message)" "Failed: $($_.Exception.Message)") }
