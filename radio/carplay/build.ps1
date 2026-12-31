# Sterownik (kompilator Microsoft MIPS dla Windows CE, jak w radio/service) i program testowy (zig, jak w radio/player).
param([string]$Sdk='C:\Hyundai\SDK\toolchain',[string]$Python='C:\Hyundai\analysis\.venv\Scripts\python.exe',[switch]$DriverOnly,[switch]$Pomiar)
$ErrorActionPreference='Stop'
$src=$PSScriptRoot; $out=Join-Path $src ($Pomiar ? 'build\pomiar':'build'); $bin=Join-Path $Sdk 'bin/I386'
$inc=Join-Path $Sdk 'ce5-standard/Include/MIPSII'; $lib=Join-Path $Sdk 'ce5-standard/Lib/MIPSII'
New-Item -ItemType Directory -Force $out | Out-Null
$oldPath=$env:Path; Push-Location $out
try {
    $env:Path="$bin;$bin/MIPS;$oldPath"
    & "$bin/MIPS/cl.exe" /nologo /c /W3 /Od /Zl /DUNICODE /D_UNICODE /DUNDER_CE=600 /D_WIN32_WCE=0x600 /DMIPS /D_MIPS_ /DMIPSII /DM81_WINCE @($Pomiar ? @('/DPOMIAR'):@()) "/I$src/driver" "/I$inc" "/FoHyundaiCPLink.obj" "$src/driver/HyundaiCPLink.c"
    if($LASTEXITCODE){throw 'Kompilacja sterownika'}
    $exports='Init','Deinit','Open','Close','Read','Write','Seek','IOControl','PowerUp','PowerDown' | ForEach-Object { "/export:CPL_$_" }
    & "$bin/link.exe" /nologo /machine:MIPS /subsystem:windowsce,6.00 /nodefaultlib /incremental:no "/libpath:$lib" /dll /entry:DllMain /out:HyundaiCPLink.dll @exports /map:HyundaiCPLink.map HyundaiCPLink.obj coredll.lib
    if($LASTEXITCODE){throw 'Laczenie sterownika'}
} finally { $env:Path=$oldPath; Pop-Location }
if($Pomiar){
    & $Python (Join-Path $src '../player/build_exe.py') (Join-Path $src 'app/Pomiar.c') (Join-Path $out 'HyundaiPomiar.exe')
    if($LASTEXITCODE){throw 'Kompilacja pomiaru'}
}elseif(-not $DriverOnly){
    & $Python (Join-Path $src 'tls/build_tls.py')
    if($LASTEXITCODE){throw 'Kompilacja TLS'}
    & $Python (Join-Path $src '../player/build_exe.py') (Join-Path $src 'app/CarPlay.c') (Join-Path $out 'HyundaiCarPlay.exe') (Join-Path $out 'tls/combined.o') | Out-Null
    if($LASTEXITCODE){throw 'Kompilacja programu'}
    & $Python (Join-Path $src 'video/build_video.py') | Out-Null
    if($LASTEXITCODE){throw 'Kompilacja odtwarzacza'}
}
Get-ChildItem $out -Include *.dll,*.exe -Recurse | Select-Object Name,Length
