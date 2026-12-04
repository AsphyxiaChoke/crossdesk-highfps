param(
  [Parameter(Mandatory = $true)]
  [string]$Version,
  [string]$BuildId = "",
  [string]$BuildDir = "",
  [string]$OutputDir = "",
  [string]$PackageTag = ""
)

$ErrorActionPreference = "Stop"

function Normalize-AppVersion {
  param(
    [Parameter(Mandatory = $true)]
    [string]$InputVersion
  )

  $prefix = ""
  $body = $InputVersion

  if ($body.StartsWith("v")) {
    $prefix = "v"
    $body = $body.Substring(1)
  }

  if ($body -match '^([0-9]+(\.[0-9]+){1,3})-([0-9]{8})-([0-9]+)$') {
    return "${prefix}$($Matches[1])-$($Matches[4])-$($Matches[3])"
  }

  return $InputVersion
}

function Convert-To-WindowsVersion {
  param(
    [Parameter(Mandatory = $true)]
    [string]$InputVersion
  )

  $body = $InputVersion -replace '^v', ''
  $baseMatch = [regex]::Match($body, '^[0-9]+(?:\.[0-9]+){0,3}')
  if (!$baseMatch.Success) {
    return "0.0.0.0"
  }

  $parts = [System.Collections.Generic.List[int]]::new()
  foreach ($part in $baseMatch.Value.Split('.')) {
    $value = [int]$part
    if ($value -gt 65535) {
      $value = 0
    }
    $parts.Add($value)
  }
  while ($parts.Count -lt 4) {
    $parts.Add(0)
  }

  return ($parts -join '.')
}

$normalizedVersion = Normalize-AppVersion -InputVersion $Version
$windowsVersion = Convert-To-WindowsVersion -InputVersion $normalizedVersion
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path

Push-Location $scriptDir
try {
  $nsisArgs = @(
    "/INPUTCHARSET", "UTF8",
    "/DVERSION=$normalizedVersion",
    "/DVERSION_NUMERIC=$windowsVersion"
  )
  if ($BuildId) {
    if ($BuildId -notmatch '^[0-9]{8}(\.[0-9]+)?$') {
      throw "Invalid BuildId: $BuildId (expected YYYYMMDD or YYYYMMDD.N)"
    }
    # 包名包含构建号，版本资源仍使用原应用版本。
    $versionBase = $normalizedVersion -replace '^v', ''
    $buildDate = $BuildId.Split('.')[0]
    if ($versionBase -match '-([0-9]{8})$') {
      if ($Matches[1] -ne $buildDate) {
        throw "Version date does not match BuildId: $Version / $BuildId"
      }
      $versionBase = $versionBase.Substring(0, $versionBase.Length - 9)
    }
    $buildTag = "v$versionBase-$BuildId"
    if ($PackageTag -and $PackageTag -cne $buildTag) {
      throw "PackageTag must match the version and BuildId: $buildTag"
    }
    $PackageTag = $buildTag
    $nsisArgs += "/DBUILD_ID=$BuildId"
  }
  if ($BuildDir) {
    $nsisArgs += "/DBUILD_DIR=$BuildDir"
  }
  if ($OutputDir) {
    $nsisArgs += "/DOUTPUT_DIR=$OutputDir"
  }
  if ($PackageTag) {
    if ($PackageTag -cnotmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$' -or $PackageTag.Contains('..')) {
      throw "Invalid PackageTag: $PackageTag"
    }
    $nsisArgs += "/DPACKAGE_TAG=$PackageTag"
  }
  $nsisArgs += "nsis_script.nsi"
  & makensis @nsisArgs
  if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
  }
} finally {
  Pop-Location
}
