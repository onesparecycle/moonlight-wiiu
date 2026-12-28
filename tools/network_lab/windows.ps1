# Build the standalone offline runner on the Windows Actions image.
$ErrorActionPreference = 'Stop'
Push-Location (Resolve-Path "$PSScriptRoot/../..")
try {
    $out = Join-Path $PSScriptRoot 'rtplab.exe'
    $src = 'third_party/moonlight-common-c'
    $compiler = 'C:\msys64\ucrt64\bin\gcc.exe'
    if (!(Test-Path $compiler)) { $compiler = 'gcc.exe' }
    & $compiler -std=gnu11 -O2 -Wall -static -s '-Wl,--no-insert-timestamp' "-I$src/src" "-I$src/enet/include" "-I$src/reedsolomon" tools/network_lab/replay.c "$src/src/RtpVideoQueue.c" "$src/reedsolomon/rs.c" -lws2_32 -o $out
    if ($LASTEXITCODE) { throw 'Network Lab compilation failed' }
    $env:RTP_LAB = $out
    python tests/network/test_replay.py
    if ($LASTEXITCODE) { throw 'Windows replay regression failed' }
} finally {
    Pop-Location
}
