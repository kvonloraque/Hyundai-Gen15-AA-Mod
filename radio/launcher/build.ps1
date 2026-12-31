# Builds the launcher, installers, restore program and the looks program into build\ and build_tlo\.
# Needs Python with ziglang: -Python <python.exe> (default: C:\Hyundai\analysis\.venv).
param([string]$Python='C:\Hyundai\analysis\.venv\Scripts\python.exe')
$ErrorActionPreference='Stop'
$b=Join-Path (Split-Path $PSScriptRoot) 'player\build_exe.py'
$list=@(@('nav_launcher.c','build\HyundaiNav.exe'),@('nav_restore.c','build\NavRestore.exe'),@('carplay_remove.c','build\CarPlayUsun.exe'),
 @('install_all.c','build\wydanie\NavInstall.exe'),@('extras_install.c','build\wydanie\DodatkiInstall.exe'),
 @('nav_launcher_tlo.c','build_tlo\HyundaiNav.exe'),@('tlo_install.c','build_tlo\TloInstall.exe'),@('HyundaiSkin.c','build_tlo\HyundaiTlo.exe'))
if(Test-Path (Join-Path $PSScriptRoot 'nav_muz_install.c')){$list+=,@('nav_muz_install.c','build\MuzykaInstall.exe')}
& $Python (Join-Path $PSScriptRoot 'ikony.py') | Out-Null; if($LASTEXITCODE){throw 'icons'}
foreach($p in $list){
  $o=Join-Path $PSScriptRoot $p[1]; New-Item -ItemType Directory -Force (Split-Path $o) | Out-Null
  & $Python $b (Join-Path $PSScriptRoot $p[0]) $o "--opt=$($p[0] -like 'nav_launcher*' ? '-Oz':'-O1')"      # the launcher must stay below 64 KB (test_nav.py launcher_size)
  if($LASTEXITCODE){throw "build failed: $($p[0])"}
}
