#requires -Version 7.2
# The private signing key stays in the publisher's current-user Windows key store.
# Pages and normal application builds never have access to it.
using namespace System.Security.Cryptography
param([switch]$Initialize)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$public = Join-Path $root 'engine/publisher.hpp'
$name = 'PokeTrail.Update.Publisher.v1'
$provider = [CngProvider]::MicrosoftSoftwareKeyStorageProvider
if (![CngKey]::Exists($name, $provider)) {
    if (!$Initialize -or (Test-Path -LiteralPath $public)) {
        throw 'Use the original release account. Never create a substitute key for an existing feed.'
    }
    $options = [CngKeyCreationParameters]::new()
    $options.Provider = $provider
    $options.KeyUsage = [CngKeyUsages]::Signing
    $options.ExportPolicy = [CngExportPolicies]::None
    $options.Parameters.Add([CngProperty]::new('Length', [BitConverter]::GetBytes([int]3072), [CngPropertyOptions]::None))
    $key = [CngKey]::Create([CngAlgorithm]::Rsa, $name, $options)
} else {
    $key = [CngKey]::Open($name, $provider)
}
$rsa = [RSACng]::new($key)
try {
    $params = $rsa.ExportParameters($false)
    if ($rsa.KeySize -ne 3072 -or [Convert]::ToHexString($params.Exponent) -ne '010001') {
        throw 'Unexpected release key parameters'
    }
    $pub = $rsa.ExportRSAPublicKey()
    $text = (@(
        '#pragma once'
        '// Public RSA-3072 key for the signed v1 update feed. Never store private keys here.'
        'namespace trail::releases {'
        ('constexpr char publisherDER[]="' + [Convert]::ToHexString($pub) + '";')
        ('constexpr char publisherModulus[]="' + [Convert]::ToHexString($params.Modulus) + '";')
        '}'
        ''
    ) -join [char]10)
    if ($Initialize -and !(Test-Path -LiteralPath $public)) {
        [IO.File]::WriteAllText($public, $text, [Text.Encoding]::ASCII)
    }
    if ([IO.File]::ReadAllText($public).Replace([string][char]13, '') -cne $text) {
        throw 'The signing account does not match the pinned publisher'
    }
    Write-Host "Public fingerprint $([Convert]::ToHexString([SHA256]::HashData($pub)))"
    if ($Initialize) {return}

    $version = (Get-Content -Raw -LiteralPath (Join-Path $root 'package.json') | ConvertFrom-Json).version
    if ($version -cnotmatch '^[1-9][0-9]{0,2}(\.(0|[1-9][0-9]{0,2})){2}$') {throw 'Invalid version'}
    $dir = Join-Path $root 'site/dist/download'
    $exe = Join-Path $root 'release/PokeTrail.exe'
    $mac = Join-Path $dir "PokeTrail-$version-macOS.zip"
    if ([Diagnostics.FileVersionInfo]::GetVersionInfo($exe).ProductVersion -ne $version) {throw 'Build Windows first'}
    $zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $dir "PokeTrail-$version-Windows.zip"))
    try {
        $stream = $zip.GetEntry('PokeTrail/PokeTrail.exe').Open()
        $inZip = [SHA256]::HashData($stream)
        $stream.Dispose()
        if ([Convert]::ToHexString($inZip) -ne (Get-FileHash -LiteralPath $exe).Hash) {throw 'Windows package is stale'}
    } finally { $zip.Dispose() }
    $payload = [IO.MemoryStream]::new()
    $payload.Write([Text.Encoding]::ASCII.GetBytes("PokeTrail-1"+[char]10+$version+[char]10))
    foreach ($file in $exe,$mac) {
        $data = [IO.File]::ReadAllBytes($file)
        if (!$data.Length -or $data.Length -gt 25MB) {throw 'Unexpected package size'}
        $payload.Write([BitConverter]::GetBytes([int]$data.Length))
        $payload.Write([SHA256]::HashData($data))
    }
    $signature = $rsa.SignData($payload.ToArray(),[HashAlgorithmName]::SHA256,[RSASignaturePadding]::Pss)
    $payload.Write($signature)
    [IO.File]::WriteAllBytes((Join-Path $dir 'update-v1.bin'),$payload.ToArray())
    Write-Host "Signed PokéTrail $version ($($payload.Length) bytes)"
} finally {
    $rsa.Dispose()
    $key.Dispose()
}
