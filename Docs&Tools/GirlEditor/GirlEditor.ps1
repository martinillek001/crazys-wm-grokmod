# Opens the girl editor with the girls of the game this folder belongs to. Started by "GirlEditor.cmd".
# A page from the disk may not read files by itself, so this little server reads and writes them for it. It listens to
# this computer only, answers nobody without the secret in the address, and touches nothing but girl files.
# Written for Windows PowerShell 5.1, plain ASCII. The tests use -NoBrowser, which only prints the address, and -Linger.
param([switch]$NoBrowser, [int]$Linger = 90)
$ErrorActionPreference = 'Stop'

# ---- the folder of the game: the nearest one above this script that has a config.xml
$here = $PSScriptRoot
$game = $here
while ($game -and -not [IO.File]::Exists([IO.Path]::Combine($game, 'config.xml'))) { $game = [IO.Path]::GetDirectoryName($game) }
if (-not $game) {
    Write-Host 'Nad timto souborem neni slozka hry s config.xml. Nahraj editor do slozky hry a spust ho znovu.'
    exit 1
}
$page = [IO.Path]::Combine($here, 'GirlEditor.html')
if (-not [IO.File]::Exists($page)) {
    Write-Host 'Vedle tohoto souboru chybi GirlEditor.html.'
    exit 1
}
$slash = [string][IO.Path]::DirectorySeparatorChar
$compare = [StringComparison]::OrdinalIgnoreCase
if ($slash -eq '/') { $compare = [StringComparison]::Ordinal }

function Get-FullPath([string]$path) {
    if ($slash -eq '/') { $path = $path.Replace('\', '/') }
    return [IO.Path]::GetFullPath([IO.Path]::Combine($game, $path))
}
function Test-Inside([string]$path, [string]$folder) {
    $folder = $folder.TrimEnd('\', '/')
    return $path.Equals($folder, $compare) -or $path.StartsWith($folder + $slash, $compare)
}
# The game itself and the folders of the girls in its config.xml. Nothing else is read or written.
function Test-Allowed([string]$path) {
    if (Test-Inside $path $game) { return $true }
    try {
        $config = New-Object Xml.XmlDocument
        $config.Load([IO.Path]::Combine($game, 'config.xml'))
        foreach ($entry in $config.DocumentElement.SelectNodes('Entry[@Key="folders.characters" or @Key="folders.arena"]')) {
            foreach ($folder in $entry.GetAttribute('Value').Split(';')) {
                if ($folder -and (Test-Inside $path (Get-FullPath $folder))) { return $true }
            }
        }
    } catch { }
    return $false
}
function Test-GirlFile([string]$path) { return $path -match '\.r?girlsx(\.\d{8}-\d{6}\.zaloha)?$' }

function Send-Bytes($context, [int]$status, [string]$type, [byte[]]$bytes) {
    $answer = $context.Response
    $answer.StatusCode = $status
    $answer.ContentType = $type
    $answer.Headers.Add('Cache-Control', 'no-store')
    $answer.Headers.Add('Referrer-Policy', 'no-referrer')
    $answer.Headers.Add('X-Frame-Options', 'DENY')
    $answer.ContentLength64 = $bytes.Length
    if ($bytes.Length) { $answer.OutputStream.Write($bytes, 0, $bytes.Length) }
    $answer.Close()
}
function Send-Text($context, [int]$status, [string]$text) {
    Send-Bytes $context $status 'text/plain; charset=utf-8' ([Text.Encoding]::UTF8.GetBytes($text))
}

# ---- the address: a free port and a secret that no other page can guess
$secretBytes = New-Object byte[] 24
$random = [Security.Cryptography.RandomNumberGenerator]::Create()
$random.GetBytes($secretBytes)
$secret = [BitConverter]::ToString($secretBytes).Replace('-', '').ToLowerInvariant()
$server = $null
for ($try = 0; $try -lt 20 -and -not $server; ++$try) {
    $probe = New-Object Net.Sockets.TcpListener ([Net.IPAddress]::Loopback), 0
    $probe.Start()
    $port = $probe.LocalEndpoint.Port
    $probe.Stop()
    $candidate = New-Object Net.HttpListener
    $candidate.Prefixes.Add("http://localhost:$port/")
    try { $candidate.Start(); $server = $candidate } catch { $candidate.Close() }
}
if (-not $server) { Write-Host 'Nepodarilo se spustit editor: zadny volny port.'; exit 1 }
$address = "http://localhost:$port/$secret/"

function Invoke-Request($context) {
    $request = $context.Request
    $way = $request.Url.AbsolutePath
    if (-not $way.StartsWith("/$secret/", [StringComparison]::Ordinal)) { Send-Text $context 404 'Not found'; return }
    $what = $way.Substring($secret.Length + 2)
    if ($what -eq '' -and $request.HttpMethod -eq 'GET') {
        # the page learns here that it does not have to ask for a folder
        $html = [IO.File]::ReadAllText($page, [Text.Encoding]::UTF8)
        $told = '<meta name="girl-editor-game" content="' + [Net.WebUtility]::HtmlEncode($game) + '">'
        $html = $html.Insert($html.IndexOf('<head>') + 6, $told)
        Send-Bytes $context 200 'text/html; charset=utf-8' ([Text.Encoding]::UTF8.GetBytes($html))
        return
    }
    if ($request.HttpMethod -ne 'POST') { Send-Text $context 404 'Not found'; return }
    if ($what -eq 'ping') { Send-Text $context 200 ''; return }
    if ($what -eq 'bye') { $script:leaving = [DateTime]::UtcNow; Send-Text $context 200 ''; return }

    $path = Get-FullPath ([Uri]::UnescapeDataString([string]$request.Headers['X-Path']))
    if (-not (Test-Allowed $path)) { Send-Text $context 403 'Outside of the game'; return }
    if ($what -eq 'list') {
        if (-not [IO.Directory]::Exists($path)) { Send-Text $context 404 'Not found'; return }
        $dirs = @([IO.Directory]::GetDirectories($path) | ForEach-Object { [IO.Path]::GetFileName($_) })
        $files = @([IO.Directory]::GetFiles($path) | ForEach-Object { [IO.Path]::GetFileName($_) } | Where-Object { Test-GirlFile $_ })
        $json = ConvertTo-Json -Compress -InputObject @{ path = $path; dirs = $dirs; files = $files }
        Send-Bytes $context 200 'application/json; charset=utf-8' ([Text.Encoding]::UTF8.GetBytes($json))
        return
    }
    $config = $path.Equals([IO.Path]::Combine($game, 'config.xml'), $compare)
    if ($what -eq 'read' -and ($config -or (Test-GirlFile $path))) {
        if (-not [IO.File]::Exists($path)) { Send-Text $context 404 'Not found'; return }
        Send-Bytes $context 200 'application/octet-stream' ([IO.File]::ReadAllBytes($path))
        return
    }
    if ($what -eq 'write' -and (Test-GirlFile $path)) {
        $body = New-Object IO.MemoryStream
        $request.InputStream.CopyTo($body)
        if ($body.Length -ne $request.ContentLength64) { Send-Text $context 400 'Incomplete'; return }
        [IO.File]::WriteAllBytes($path, $body.ToArray())
        Send-Text $context 200 ''
        return
    }
    Send-Text $context 403 'Not a girl file'
}

if ($NoBrowser) { Write-Host $address }
else {
    Write-Host 'Editor divek bezi. Tohle okno nech otevrene, po zavreni editoru se zavre samo.'
    Start-Process $address
}
# When the page goes away it says so. A reload or a second tab is heard of again within $Linger seconds, otherwise this ends.
$script:leaving = $null
try {
    while ($true) {
        $next = $server.GetContextAsync()
        while (-not $next.Wait(500)) {
            if ($script:leaving -and ([DateTime]::UtcNow - $script:leaving).TotalSeconds -gt $Linger) { return }
        }
        $context = $next.Result
        $script:leaving = $null
        try { Invoke-Request $context } catch {
            try { Send-Text $context 500 $_.Exception.Message } catch { }
        }
    }
} finally { $server.Close() }
