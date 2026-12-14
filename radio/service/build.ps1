# Driver and service for the radio. Needs Microsoft's MIPS compiler for Windows CE (cl.exe, link.exe) and the CE 5
# standard SDK, neither of which is included: -Sdk <folder> with bin\I386\MIPS\cl.exe, bin\I386\link.exe, ce5-standard\.
param([Parameter(Mandatory)][string]$Sdk)
$ErrorActionPreference='Stop'
$src=$PSScriptRoot; $out=Join-Path $src 'build'; $bin=Join-Path $Sdk 'bin/I386'
$inc=Join-Path $Sdk 'ce5-standard/Include/MIPSII'; $lib=Join-Path $Sdk 'ce5-standard/Lib/MIPSII'
New-Item -ItemType Directory -Force $out | Out-Null
$oldPath=$env:Path; Push-Location $out
try {
    $env:Path="$bin;$bin/MIPS;$oldPath"
    $flags=@('/nologo','/c','/W3','/Od','/Zl','/DUNICODE','/D_UNICODE','/DUNDER_CE=600','/D_WIN32_WCE=0x600','/DMIPS','/D_MIPS_','/DMIPSII','/DM81_WINCE',"/I$src","/I$inc")
    foreach($part in 'HyundaiCapture103','HyundaiDiag103'){ $o=$flags; if($part -eq 'HyundaiDiag103'){$o=$flags -replace '^/Od$','/O2'}; & (Join-Path $bin 'MIPS/cl.exe') @o "/Fo$part.obj" (Join-Path $src "$part.c"); if($LASTEXITCODE){throw "Compiler failed for $part"} }
    $opts=@('/nologo','/machine:MIPS','/subsystem:windowsce,6.00','/nodefaultlib','/incremental:no',"/libpath:$lib")
    & (Join-Path $bin 'link.exe') @opts /entry:DiagEntry /out:HyundaiDiag103.exe HyundaiDiag103.obj coredll.lib; if($LASTEXITCODE){throw 'EXE link failed'}
    $exports='Init','Deinit','Open','Close','Read','Write','Seek','IOControl','PowerUp','PowerDown' | ForEach-Object { "/export:CAP_$_" }
    & (Join-Path $bin 'link.exe') @opts /dll /entry:DllMain /out:HyundaiCapture103.dll @exports HyundaiCapture103.obj coredll.lib; if($LASTEXITCODE){throw 'DLL link failed'}
} finally { $env:Path=$oldPath; Pop-Location }
