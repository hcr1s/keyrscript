$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$publish = Join-Path $root '..\tests\build'
$archivePath = Join-Path $publish 'senda-0.6.8-windows-x64.zip'
$exe = Join-Path $publish 'senda.exe'
$launcher = Join-Path $publish 'senda-run.exe'
if (-not (Test-Path -LiteralPath $exe) -or -not (Test-Path -LiteralPath $launcher)) { throw 'Build Senda before packaging.' }
$files = @{ 'senda.exe' = $exe; 'senda-run.exe' = $launcher }
foreach ($name in @('README.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'Install Senda.cmd', 'Uninstall Senda.cmd')) { $files[$name] = Join-Path $root $name }
foreach ($directory in @('docs', 'examples', 'licenses', 'tools')) {
    foreach ($file in Get-ChildItem -LiteralPath (Join-Path $root $directory) -File) {
        $files[$directory + '/' + $file.Name] = $file.FullName
    }
}
$stream = [IO.File]::Open($archivePath, [IO.FileMode]::Create)
try {
    $zip = New-Object IO.Compression.ZipArchive($stream, [IO.Compression.ZipArchiveMode]::Create, $true)
    try {
        foreach ($name in $files.Keys | Sort-Object) {
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $files[$name], $name, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        }
    } finally { $zip.Dispose() }
} finally { $stream.Dispose() }
$hashes = foreach ($path in @($archivePath, $exe, $launcher)) {
    (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() + '  ' + [IO.Path]::GetFileName($path)
}
[IO.File]::WriteAllText((Join-Path $publish 'SHA256SUMS.txt'), ($hashes -join "`n") + "`n", (New-Object Text.UTF8Encoding($false)))
Write-Output "Packaged $archivePath ($((Get-Item -LiteralPath $archivePath).Length) bytes)."
