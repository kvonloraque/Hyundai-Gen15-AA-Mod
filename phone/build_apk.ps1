# Builds build\PrzekaznikAA.apk without Gradle: aapt2 (resources + manifest), javac (Java 8 level against
# android.jar), d8 (dex, desugaring), zipalign, apksigner.
# Without parameters: local debug key in build\debug.keystore; releases: -Keystore <file> -PasswordFile <file>.
param([string]$Keystore='',[string]$PasswordFile='')
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$sdk=Join-Path $env:LOCALAPPDATA 'Android\Sdk'
$bt=Join-Path $sdk 'build-tools\36.0.0'
$jar=Join-Path $sdk 'platforms\android-36\android.jar'
$b=Join-Path $root 'build'
Remove-Item -Recurse -Force "$b\apk","$b\classes","$b\dex" -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$b\apk","$b\classes","$b\dex" | Out-Null
& "$bt\aapt2.exe" compile --dir (Join-Path $root 'res') -o "$b\apk\res.zip"; if($LASTEXITCODE){throw 'aapt2 compile'}
& "$bt\aapt2.exe" link -I $jar --manifest (Join-Path $root 'AndroidManifest.xml') --min-sdk-version 26 --target-sdk-version 34 `
  -o "$b\apk\base.apk" "$b\apk\res.zip"; if($LASTEXITCODE){throw 'aapt2 link'}
$src=Get-ChildItem (Join-Path $root 'src') -Recurse -Filter *.java | ForEach-Object FullName
& javac -nowarn -Xlint:-options -source 8 -target 8 -bootclasspath "$jar;$bt\core-lambda-stubs.jar" -encoding UTF-8 -d "$b\classes" @src; if($LASTEXITCODE){throw 'javac'}
$cls=Get-ChildItem "$b\classes" -Recurse -Filter *.class | ForEach-Object FullName
& "$bt\d8.bat" --release --min-api 26 --lib $jar --output "$b\dex" @cls; if($LASTEXITCODE){throw 'd8'}
Copy-Item "$b\apk\base.apk" "$b\apk\unsigned.apk"
Add-Type -AssemblyName System.IO.Compression,System.IO.Compression.FileSystem
$z=[IO.Compression.ZipFile]::Open("$b\apk\unsigned.apk",'Update')
try{[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z,"$b\dex\classes.dex",'classes.dex')|Out-Null}finally{$z.Dispose()}
& "$bt\zipalign.exe" -f -p 4 "$b\apk\unsigned.apk" "$b\apk\aligned.apk"; if($LASTEXITCODE){throw 'zipalign'}
if(!$Keystore){
$ks="$b\debug.keystore"
if(!(Test-Path $ks)){& keytool -genkeypair -keystore $ks -storepass android -keypass android -alias relay -keyalg RSA -keysize 2048 -validity 10000 -dname 'CN=Hyundai Relay test' | Out-Null}
& "$bt\apksigner.bat" sign --ks $ks --ks-pass pass:android --key-pass pass:android --out "$b\PrzekaznikAA.apk" "$b\apk\aligned.apk"
}else{
& "$bt\apksigner.bat" sign --ks $Keystore --ks-key-alias relay --ks-pass "file:$PasswordFile" --out "$b\PrzekaznikAA.apk" "$b\apk\aligned.apk"
}
if($LASTEXITCODE){throw 'apksigner'}
& "$bt\apksigner.bat" verify "$b\PrzekaznikAA.apk"; if($LASTEXITCODE){throw 'verify'}
Get-Item "$b\PrzekaznikAA.apk" | Select-Object FullName,Length
