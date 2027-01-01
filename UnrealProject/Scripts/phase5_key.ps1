# Generate one random AES-256 key per edition, persisted only as a current-user DPAPI blob.
param([Parameter(Mandatory=$true)][ValidateSet('P5D','P5F')] [string]$Variant)
$ErrorActionPreference='Stop'
$base=(Resolve-Path (Join-Path $PSScriptRoot "../../Builds/$Variant")).Path
$ini=Join-Path $base 'Lab/Config/DefaultCrypto.ini'
$blob=Join-Path $base 'Shipping.dpapi'
if (Test-Path -LiteralPath $ini) {throw 'Unexpected existing Crypto config'}
if (!(Test-Path -LiteralPath $blob)) {
    $random=[System.Security.Cryptography.RandomNumberGenerator]::Create()
    $bytes=New-Object byte[] 32
    try { $random.GetBytes($bytes) } finally { $random.Dispose() }
    $secure=ConvertTo-SecureString ([Convert]::ToBase64String($bytes)) -AsPlainText -Force
    [Array]::Clear($bytes,0,32)
    ConvertFrom-SecureString $secure | Set-Content -Encoding ASCII -LiteralPath $blob
}
$secret=Get-Content -LiteralPath $blob | ConvertTo-SecureString
$key=[System.Net.NetworkCredential]::new('',$secret).Password
if ([Convert]::FromBase64String($key).Length -ne 32) { throw 'Invalid project key' }
@('[/Script/CryptoKeys.CryptoKeysSettings]',"EncryptionKey=$key",
'bEncryptPakIniFiles=True','bEncryptPakIndex=True','bEncryptUAssetFiles=True',
'bEncryptAllAssetFiles=True','bEnablePakSigning=False') | Set-Content -Encoding ASCII -LiteralPath $ini
'Prepared private build settings'
