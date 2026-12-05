param(
    [Parameter(Mandatory)]
    [string] $ApplicationDirectory
)

$ErrorActionPreference = 'Stop'
$application = (Resolve-Path -LiteralPath $ApplicationDirectory).ProviderPath
$directory = Join-Path $application 'tools/as3'
New-Item -ItemType Directory -Path $directory -Force | Out-Null

$tools = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'as3-tools.json') | ConvertFrom-Json

foreach ($tool in $tools) {
    $destination = Join-Path $directory $tool.Name
    if ((Test-Path -LiteralPath $destination) -and (Get-FileHash -LiteralPath $destination).Hash -eq $tool.sha256) {
        continue
    }
    $download = Join-Path $directory ([guid]::NewGuid().ToString() + '.download')
    try {
        Invoke-WebRequest -Uri $tool.Url -OutFile $download
        if ((Get-FileHash -LiteralPath $download).Hash -ne $tool.sha256) {
            throw "Unexpected checksum / Somme de contrôle inattendue ($($tool.Name))"
        }
        Move-Item -LiteralPath $download -Destination $destination -Force
    } finally {
        if (Test-Path -LiteralPath $download) {
            Remove-Item -LiteralPath $download
        }
    }
}
Write-Output $directory
