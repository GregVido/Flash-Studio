param([string]$Cache)

$ErrorActionPreference = 'Stop'
$directory = Join-Path $PSScriptRoot '../src/FlashCore'
$source = Join-Path $directory 'WebWasmKernels.wat'
$header = Join-Path $directory 'WebWasmKernels.inc'
$temporary = [IO.Path]::GetTempFileName()
try {
    $options = @('exec', '--yes', '--package=wabt@1.0.39')
    if ($Cache) { $options += @('--cache', $Cache) }
    npm @options -- wat2wasm $source -o $temporary
    if ($LASTEXITCODE -ne 0) { throw 'wat2wasm failed.' }
    $bytes = [IO.File]::ReadAllBytes($temporary)
    $lines = @('// Generated from WebWasmKernels.wat by scripts/build-web-wasm.ps1.')
    for ($index = 0; $index -lt $bytes.Length; $index += 16) {
        $last = [Math]::Min($bytes.Length - 1, $index + 15)
        $hex = $bytes[$index..$last] | ForEach-Object { '0x{0:x2}' -f $_ }
        $lines += '    ' + ($hex -join ', ') + ','
    }
    [IO.File]::WriteAllText($header, ($lines -join "`n") + "`n")
}
finally {
    Remove-Item -LiteralPath $temporary -ErrorAction SilentlyContinue
}
