param(
  [Parameter(Mandatory = $true)]
  [string]$Version,
  [string]$BuildId,
  [string]$BuildRoot,
  [string]$OutputDir,
  [switch]$Portable,
  [switch]$PreprocessOnly
)

& (Join-Path $PSScriptRoot "pkg.ps1") @PSBoundParameters -Arch x64
exit $LASTEXITCODE
