param(
    [Parameter(Mandatory = $true)][string]$ProjectDir,
    [Parameter(Mandatory = $true)][ValidatePattern('^[A-Za-z0-9_]+$')][string]$TargetName,
    [Parameter(Mandatory = $true)][ValidatePattern('^[A-Za-z0-9_]+$')][string]$Platform,
    [Parameter(Mandatory = $true)][ValidatePattern('^[A-Za-z0-9_]+$')][string]$Configuration
)

$ErrorActionPreference = 'Stop'
# UBT invokes this after a successful normal target build, before staging.
$outputDir = Join-Path $ProjectDir "Binaries/$Platform/BuildInfo"
[System.IO.Directory]::CreateDirectory($outputDir) | Out-Null
$outputPath = Join-Path $outputDir "$TargetName-$Configuration.ini"
$now = [DateTime]::UtcNow
$buildId = $now.ToString('yyyyMMdd-HHmmss-fff', [Globalization.CultureInfo]::InvariantCulture)
$buildUtc = $now.ToString("yyyy-MM-dd'T'HH:mm:ss.fff'Z'", [Globalization.CultureInfo]::InvariantCulture)
$content = @"
[BuildInfo]
BuildId=$buildId
BuildUtc=$buildUtc
Target=$TargetName
Configuration=$Configuration
Platform=$Platform
"@

# Publish atomically so readers never see a partially written INI.
$temporaryPath = "$outputPath.$([Guid]::NewGuid().ToString('N')).tmp"
try {
    [System.IO.File]::WriteAllText($temporaryPath, $content, [System.Text.UTF8Encoding]::new($false))
    if ([System.IO.File]::Exists($outputPath)) {
        [System.IO.File]::Replace($temporaryPath, $outputPath, [System.Management.Automation.Language.NullString]::Value)
    } else {
        [System.IO.File]::Move($temporaryPath, $outputPath)
    }
    Write-Host "Build ID: $buildId ($TargetName $Platform $Configuration)"
} finally {
    if ([System.IO.File]::Exists($temporaryPath)) {
        [System.IO.File]::Delete($temporaryPath)
    }
}
