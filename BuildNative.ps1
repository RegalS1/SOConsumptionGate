$ErrorActionPreference='Stop'
$commit='5bf0ee911e9a4218638617271940cc4103a52e97'
function Invoke-CheckedCommand([string]$program,[string[]]$arguments) {
    & $program @arguments
    if($LASTEXITCODE -ne 0){throw "$program failed with $LASTEXITCODE"}
}
Push-Location $PSScriptRoot
try {
    if(!(Test-Path 'commonlibf4')){
        Invoke-CheckedCommand 'git' @('clone','--no-checkout','https://github.com/libxse/commonlibf4.git','commonlibf4')
        Invoke-CheckedCommand 'git' @('-C','commonlibf4','checkout','--detach',$commit)
    }
    if(!(Test-Path 'commonlibf4/.git')){throw 'Expected a Git checkout at Native/commonlibf4. Use a fresh build folder.'}
    $current=git -C commonlibf4 rev-parse HEAD
    if($current -ne $commit){throw 'CommonLibF4 revision mismatch. Use a fresh build folder.'}
    if(git -C commonlibf4 status --porcelain --untracked-files=no){throw 'CommonLibF4 has local changes. Use a fresh build folder.'}
    Invoke-CheckedCommand 'git' @('-C','commonlibf4','submodule','update','--init','--recursive')
    if(!(Test-Path 'commonlibf4/lib/commonlib-shared/xmake.lua')){throw 'Missing commonlib-shared'}
    Invoke-CheckedCommand 'xmake' @('config','-y','--mode=releasedbg','--arch=x64','--toolchain=msvc')
    Invoke-CheckedCommand 'xmake' @('build','-y','-vD','SOConsumptionGate')
    if(!(Test-Path 'SOConsumptionGate.dll')){throw 'Native build produced no DLL'}
    $image=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Resolve-Path 'SOConsumptionGate.dll').Path))
    foreach($symbol in @('F4SEPlugin_Load','F4SEPlugin_Version')){
        if(!$image.Contains($symbol)){throw "Missing symbol $symbol"}
    }
    Get-FileHash SOConsumptionGate.dll
} finally {Pop-Location}
