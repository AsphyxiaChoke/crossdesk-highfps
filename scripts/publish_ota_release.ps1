$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot 'publish_ota_release.py'
if (Get-Command py -ErrorAction SilentlyContinue) {
    & py -3 -B -u $script @args
} else {
    & python -B -u $script @args
}
exit $LASTEXITCODE
