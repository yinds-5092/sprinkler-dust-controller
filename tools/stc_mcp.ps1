param(
    [string]$Tool = 'list',
    [string]$ArgsJson = '{}'
)
$ErrorActionPreference = 'Stop'
$uri = 'https://help.stcaimcu.com/mcp'

$initBody = '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"doubao-agent","version":"1.0"}}}'
$r = Invoke-WebRequest -Uri $uri -Method Post -Body $initBody -ContentType 'application/json' -Headers @{ Accept = 'application/json, text/event-stream' } -TimeoutSec 40
$sid = $r.Headers['Mcp-Session-Id']
if (-not $sid) { $sid = $r.Headers['mcp-session-id'] }
$hdr = @{ Accept = 'application/json, text/event-stream'; 'Mcp-Session-Id' = "$sid" }

if ($Tool -eq 'list') {
    $body = '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}'
} else {
    $body = '{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"' + $Tool + '","arguments":' + $ArgsJson + '}}'
}

$r2 = Invoke-WebRequest -Uri $uri -Method Post -Body $body -ContentType 'application/json' -Headers $hdr -TimeoutSec 120
$raw = $r2.Content

# SSE 响应：抽取 data 行
if ($raw -match '^\s*(event|data):') {
    $datas = @()
    foreach ($line in ($raw -split "`r?`n")) {
        if ($line -like 'data:*') {
            $datas += $line.Substring(5).Trim()
            }
    }
    $raw = $datas -join "`n"
}
Write-Output $raw
