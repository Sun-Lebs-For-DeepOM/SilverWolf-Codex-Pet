param([switch]$Test,[switch]$NativeOnly,[switch]$Headless)
$ErrorActionPreference='Stop'
function Assert-Build { if($LASTEXITCODE){throw "Failed ($LASTEXITCODE)"} }
Push-Location "$PSScriptRoot/src"
try {
    New-Item -ItemType Directory -Force ../out | Out-Null
    windres -DFINAL_ICON assets.rc -O coff -o ../out/assets.o
    Assert-Build
    $flags=@('-O2','-std=c++17','-DUNICODE','-D_UNICODE','-finput-charset=UTF-8','-static','-s','../out/assets.o','-ld3d11','-ldxgi','-ldxguid','-lwindowscodecs','-lole32','-loleaut32','-luuid','-lgdi32','-luser32','-lshell32','-lpsapi','-lwtsapi32','-Wl,--dynamicbase,--nxcompat')
    g++ hybrid.cpp -municode -mwindows -o ../out/WolfHybrid.exe @flags
    Assert-Build
    if($Test){
        $cases=@('status_test')
        if(!$Headless){$cases+='typing_test','integration'}
        foreach($caseName in $cases){
            g++ "$caseName.cpp" -o "../out/$caseName.exe" @flags
            Assert-Build
            & "../out/$caseName.exe"
            Assert-Build
        }
    }
    if(!$NativeOnly){
        $compiler="$env:windir/Microsoft.NET/Framework64/v4.0.30319/csc.exe"
        $options=@('/nologo','/platform:x64','/codepage:65001','/optimize+','/win32icon:../assets/face.ico','/resource:../assets/pet.json,pet.json','/resource:../assets/silverwolf-3d.webp,silverwolf-3d.webp','/resource:../out/WolfHybrid.exe,WolfHybrid.exe')
        & $compiler @options /target:winexe /out:../out/SilverWolf-Setup-x64.exe Setup.cs
        Assert-Build
        if($Test){
            & $compiler @options /define:TEST /out:../out/setup_test.exe Setup.cs
            Assert-Build
            & ../out/setup_test.exe
            Assert-Build
        }
    }
} finally { Pop-Location }
