$ErrorActionPreference = 'Stop'

$cubeIdeRoot = 'C:\STInstall\CubeIDE_2.0.0\STM32CubeIDE_2.0.0\STM32CubeIDE\plugins'
$gcc = Get-ChildItem -LiteralPath $cubeIdeRoot -Recurse -File -Filter 'arm-none-eabi-gcc.exe' |
    Select-Object -First 1
$make = Get-ChildItem -LiteralPath $cubeIdeRoot -Recurse -File -Filter 'make.exe' |
    Select-Object -First 1

if (-not $gcc -or -not $make) {
    throw '未找到 STM32CubeIDE 自带的 GNU Arm 工具链或 make。'
}

$env:Path = "$($gcc.DirectoryName);$($make.DirectoryName);$env:Path"
& $make.FullName clean
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $make.FullName -j4
exit $LASTEXITCODE
