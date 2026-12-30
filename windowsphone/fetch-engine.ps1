# Fetches the newest prebuilt Clockwise web engine (clockwise.js + clockwise.wasm) from the
# upstream release into windowsphone\www\engine\.  The engine files are not kept in git.
param([string]$Version = "latest", [string]$Repo = "gigachadtrey/clockwise-modded")
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force -Path "www\engine" | Out-Null
$zip = Join-Path $env:TEMP "clockwise-web-wasm.zip"
$url = "https://github.com/$Repo/releases/$(if ($Version -eq "latest") { "latest/download" } else { "download/$Version" })/Clockwise-web-wasm.zip"
Write-Host "Downloading $url"
Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing
Add-Type -AssemblyName System.IO.Compression.FileSystem
$tmp = Join-Path $env:TEMP "clockwise-web-wasm"
if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
[System.IO.Compression.ZipFile]::ExtractToDirectory($zip, $tmp)
Copy-Item (Join-Path $tmp "clockwise.js") "www\engine\clockwise.js" -Force
Copy-Item (Join-Path $tmp "clockwise.wasm") "www\engine\clockwise.wasm" -Force
Remove-Item -Recurse -Force $tmp, $zip
Get-ChildItem "www\engine"
