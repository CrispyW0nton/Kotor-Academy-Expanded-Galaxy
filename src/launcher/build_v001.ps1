param([switch]$Publish, [string]$PublishDirectory)
$ErrorActionPreference = 'Stop'
$laneRoot = Split-Path -Parent $PSScriptRoot
$env:DOTNET_CLI_HOME = Join-Path $laneRoot 'scratch_v001/dotnet-home'
$env:DOTNET_SKIP_FIRST_TIME_EXPERIENCE = '1'
$env:DOTNET_CLI_TELEMETRY_OPTOUT = '1'
$env:DOTNET_NOLOGO = '1'
$env:NUGET_PACKAGES = Join-Path $laneRoot 'scratch_v001/nuget'
$env:TEMP = Join-Path $laneRoot 'scratch_v001/temp'
$env:TMP = $env:TEMP
$env:KJA_TEST_ROOT = Join-Path $laneRoot ('test_fixtures_v001/' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $env:DOTNET_CLI_HOME,$env:NUGET_PACKAGES,$env:TEMP,$env:KJA_TEST_ROOT | Out-Null
$uiProject = Join-Path $PSScriptRoot 'src/Launcher.Wpf/Launcher.Wpf.csproj'
$testProject = Join-Path $PSScriptRoot 'tests/Launcher.Tests/Launcher.Tests.csproj'
& dotnet build $uiProject -c Release --disable-build-servers /p:UseSharedCompilation=false
if ($LASTEXITCODE) { throw 'WPF build failed' }
& dotnet run --project $testProject -c Release --disable-build-servers /p:UseSharedCompilation=false
if ($LASTEXITCODE) { throw 'Logic tests failed' }
if ($Publish) {
    if (-not $PublishDirectory) { throw 'Choose a new versioned publish directory inside LAUNCH02.' }
    $resolvedOutput = [IO.Path]::GetFullPath($PublishDirectory)
    $resolvedLane = [IO.Path]::GetFullPath($laneRoot) + [IO.Path]::DirectorySeparatorChar
    if (-not $resolvedOutput.StartsWith($resolvedLane,[StringComparison]::OrdinalIgnoreCase) -or (Test-Path -LiteralPath $resolvedOutput)) {
        throw 'Publish output must be an absent directory inside LAUNCH02.'
    }
    & dotnet publish $uiProject -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:PublishTrimmed=false -p:EnableCompressionInSingleFile=false -p:UseSharedCompilation=false --disable-build-servers -o $resolvedOutput
    if ($LASTEXITCODE) { throw 'Offline publish failed. No feeds or downloads have been added.' }
}
