# Opens the prompt builder. Started by "PromptBuilder.cmd".
# A page from the disk may not write files, so this little server keeps prompty.json for it. It listens to this computer
# only, answers nobody without the secret in the address, and touches nothing but prompty.json and its copies in "zalohy".
# Written for Windows PowerShell 5.1, plain ASCII. The tests use -NoBrowser, which only prints the address, and -Linger.
param([switch]$NoBrowser, [int]$Linger = 90)
$ErrorActionPreference = 'Stop'

$here = $PSScriptRoot
$page = [IO.Path]::Combine($here, 'PromptBuilder.html')
$file = [IO.Path]::Combine($here, 'prompty.json')
$temp = [IO.Path]::Combine($here, 'prompty.json.tmp')
$copies = [IO.Path]::Combine($here, 'zalohy')
$keep = 10
if (-not [IO.File]::Exists($page)) {
    Write-Host 'Vedle tohoto souboru chybi PromptBuilder.html.'
    exit 1
}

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
# The version of the saved file is the hash of its content, so a second window or a change by hand is noticed.
function Get-Version([byte[]]$bytes) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-', '').ToLowerInvariant() } finally { $sha.Dispose() }
}
function Get-Copies([string]$pattern) {
    if (-not [IO.Directory]::Exists($copies)) { return @() }
    return @([IO.Directory]::GetFiles($copies) | ForEach-Object { [IO.Path]::GetFileName($_) } | Where-Object { $_ -match $pattern } | Sort-Object -Descending)
}
$daily = '^prompty-\d{4}-\d{2}-\d{2}\.json$'
$extra = '^prompty-\d{4}-\d{2}-\d{2}-\d{6}(-\d{3})?\.json$'
# The state before the first change of each day stays, and also what a forced save replaces. Ten of each are kept.
function Save-Copy([bool]$forced) {
    if (-not [IO.File]::Exists($file)) { return }
    [void][IO.Directory]::CreateDirectory($copies)
    $name = 'prompty-' + [DateTime]::Now.ToString('yyyy-MM-dd') + '.json'
    if ($forced) { $name = 'prompty-' + [DateTime]::Now.ToString('yyyy-MM-dd-HHmmss-fff') + '.json' }
    $target = [IO.Path]::Combine($copies, $name)
    if ([IO.File]::Exists($target)) { return }
    [IO.File]::Copy($file, $target)
    foreach ($pattern in @($daily, $extra)) {
        foreach ($old in @(Get-Copies $pattern | Select-Object -Skip $keep)) { [IO.File]::Delete([IO.Path]::Combine($copies, $old)) }
    }
}
# First a whole new file, then one step that puts it in the place of the old one: a power cut leaves one or the other.
function Write-Safely([byte[]]$bytes) {
    $stream = New-Object IO.FileStream $temp, ([IO.FileMode]::Create), ([IO.FileAccess]::Write)
    try { $stream.Write($bytes, 0, $bytes.Length); $stream.Flush($true) } finally { $stream.Dispose() }
    if ([IO.File]::Exists($file)) { [IO.File]::Replace($temp, $file, [NullString]::Value) }
    else { [IO.File]::Move($temp, $file) }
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
if (-not $server) { Write-Host 'Nepodarilo se spustit skladac: zadny volny port.'; exit 1 }
$address = "http://localhost:$port/$secret/"

function Invoke-Request($context) {
    $request = $context.Request
    $way = $request.Url.AbsolutePath
    if (-not $way.StartsWith("/$secret/", [StringComparison]::Ordinal)) { Send-Text $context 404 'Not found'; return }
    $what = $way.Substring($secret.Length + 2)
    if ($what -eq '' -and $request.HttpMethod -eq 'GET') {
        $html = [IO.File]::ReadAllText($page, [Text.Encoding]::UTF8)
        $html = $html.Insert($html.IndexOf('<head>') + 6, '<meta name="prompt-builder-server" content="1">')
        Send-Bytes $context 200 'text/html; charset=utf-8' ([Text.Encoding]::UTF8.GetBytes($html))
        return
    }
    if ($request.HttpMethod -ne 'POST') { Send-Text $context 404 'Not found'; return }
    if ($what -eq 'ping') { Send-Text $context 200 ''; return }
    if ($what -eq 'bye') { $script:leaving = [DateTime]::UtcNow; Send-Text $context 200 ''; return }
    if ($what -eq 'load') {
        if (-not [IO.File]::Exists($file)) { Send-Text $context 404 ''; return }
        $bytes = [IO.File]::ReadAllBytes($file)
        $context.Response.Headers.Add('X-Version', (Get-Version $bytes))
        Send-Bytes $context 200 'application/json; charset=utf-8' $bytes
        return
    }
    if ($what -eq 'save') {
        $body = New-Object IO.MemoryStream
        $request.InputStream.CopyTo($body)
        if ($body.Length -ne $request.ContentLength64 -or $body.Length -lt 2) { Send-Text $context 400 'Incomplete'; return }
        $forced = $request.Headers['X-Force'] -eq '1'
        $now = 'none'
        if ([IO.File]::Exists($file)) { $now = Get-Version ([IO.File]::ReadAllBytes($file)) }
        if (-not $forced -and $now -ne $request.Headers['X-Base']) { Send-Text $context 409 'Changed'; return }
        Save-Copy $forced
        $bytes = $body.ToArray()
        Write-Safely $bytes
        $context.Response.Headers.Add('X-Version', (Get-Version $bytes))
        Send-Text $context 200 ''
        return
    }
    if ($what -eq 'backups') {
        $names = @(@(Get-Copies $daily) + @(Get-Copies $extra) | Sort-Object -Descending)
        $json = ConvertTo-Json -Compress -InputObject $names
        Send-Bytes $context 200 'application/json; charset=utf-8' ([Text.Encoding]::UTF8.GetBytes($json))
        return
    }
    if ($what -eq 'backup') {
        $name = [string]$request.Headers['X-Name']
        if ($name -notmatch $daily -and $name -notmatch $extra) { Send-Text $context 403 'Not a copy'; return }
        $path = [IO.Path]::Combine($copies, $name)
        if (-not [IO.File]::Exists($path)) { Send-Text $context 404 ''; return }
        Send-Bytes $context 200 'application/json; charset=utf-8' ([IO.File]::ReadAllBytes($path))
        return
    }
    if ($what -eq 'aside') {
        if ([IO.File]::Exists($file)) {
            [IO.File]::Move($file, [IO.Path]::Combine($here, 'prompty-poskozene-' + [DateTime]::Now.ToString('yyyyMMdd-HHmmss-fff') + '.json'))
        }
        Send-Text $context 200 ''
        return
    }
    Send-Text $context 404 'Not found'
}

if ($NoBrowser) { Write-Host $address }
else {
    Write-Host 'Skladac promptu bezi. Tohle okno nech otevrene, po zavreni skladace se zavre samo.'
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
