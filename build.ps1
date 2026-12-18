param(
    [string]$Framework="$PSScriptRoot/../Codex-3D-Pet",
    [switch]$Test,[switch]$Headless
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Framework).Path
$pin=(Get-Content -Raw "$PSScriptRoot/framework.lock").Trim()
if((git -C $root rev-parse HEAD) -ne $pin){throw "Expected Codex-3D-Pet commit $pin. See README.md."}
& "$root/build.ps1" -Pack "$PSScriptRoot/assets" -Test:$Test -Headless:$Headless
if($LASTEXITCODE){throw 'Framework build failed'}
New-Item -Type Directory -Force "$PSScriptRoot/out" | Out-Null
Copy-Item -LiteralPath "$root/out/silverwolf-3d/silverwolf-3d-Setup-x64.exe" -Destination "$PSScriptRoot/out/SilverWolf-Setup-x64.exe" -Force
Write-Output "$PSScriptRoot/out/SilverWolf-Setup-x64.exe"
