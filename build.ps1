# build.ps1 —— STC8H8K64U 固件一键编译
# 用法：在工程目录执行  .\build.ps1

Set-Location $PSScriptRoot

$env:C51INC = 'D:\Keil_v5\C51\INC'
$env:C51LIB = 'D:\Keil_v5\C51\LIB'
$BIN = 'D:\Keil_v5\C51\BIN'

$srcs = @('app','bsp_lcd','bsp_rtc','bsp_ir','bsp_io','bsp_flash','bsp_wdt','cfg','ctrl','ui','ui_text','modbus')

Remove-Item *.obj, *.OMF, *.m51, *.HEX, spray.lin -Force -ErrorAction SilentlyContinue

$fail = $false
foreach($s in $srcs){
    $o = & "$BIN\C51.EXE" "$s.c" DEBUG OBJECTEXTEND PRINT 2>&1
    if($LASTEXITCODE -ne 0){
        Write-Host "C51 FAIL: $s" -ForegroundColor Red
        $o | Select-Object -Last 20
        $fail = $true
    } else {
        Write-Host "  c51  $s" -ForegroundColor DarkGray
    }
}
if($fail){ exit 1 }

$objs = ($srcs | ForEach-Object { "$_.obj" }) -join ','
"$objs TO spray.OMF" | Out-File -Encoding ascii spray.lin

$o = & "$BIN\BL51.EXE" '@spray.lin' 2>&1
$o | Select-String -Pattern 'ERROR|Program Size|LINK'
if($o -match ' ERROR '){ exit 1 }

& "$BIN\OH51.EXE" 'spray.OMF' 'HEXfile(spray.HEX)' | Out-Null
if(-not (Test-Path spray.HEX)){ Write-Host 'OH51 FAIL' -ForegroundColor Red; exit 1 }

$f = Get-Item spray.HEX
Write-Host "BUILD OK -> $($f.FullName)  ($($f.Length) bytes)" -ForegroundColor Green
