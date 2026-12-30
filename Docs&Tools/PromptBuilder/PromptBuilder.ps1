# Opens the prompt builder. Started by "PromptBuilder.cmd".
# A page from the disk may not write files, so this little server keeps the prompts for it. It listens to this computer
# only, answers nobody without the secret in the address, and touches nothing but prompty.json, the girls in "divky" and
# the copies of both in "zalohy".
# Written for Windows PowerShell 5.1, plain ASCII. The tests use -NoBrowser, which only prints the address, and -Linger.
param([switch]$NoBrowser, [int]$Linger = 90)
$ErrorActionPreference = 'Stop'

$here = $PSScriptRoot
$page = [IO.Path]::Combine($here, 'PromptBuilder.html')
$main = [IO.Path]::Combine($here, 'prompty.json')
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
# Copies are folders with the date. Those of the first version were single files, which are still offered and read.
$daily = '^(prompty-)?\d{4}-\d{2}-\d{2}(\.json)?$'
$extra = '^(prompty-)?\d{4}-\d{2}-\d{2}-\d{6}(-\d{3})?(\.json)?$'
$own = '^(prompty\.json|divky/[^\\/:*?"<>|\x00-\x1f]+\.json)$'
function Get-Copies([string]$pattern) {
    if (-not [IO.Directory]::Exists($copies)) { return @() }
    return @([IO.Directory]::GetFileSystemEntries($copies) | ForEach-Object { [IO.Path]::GetFileName($_) } |
        Where-Object { $_ -match $pattern } | Sort-Object -Descending -Property { $_ -replace '^prompty-|\.json$', '' })
}
# prompty.json and the girls in a folder: name for the page and path
function Get-Files([string]$folder) {
    $found = @()
    $one = [IO.Path]::Combine($folder, 'prompty.json')
    if ([IO.File]::Exists($one)) { $found += @{ name = 'prompty.json'; path = $one } }
    $inner = [IO.Path]::Combine($folder, 'divky')
    if ([IO.Directory]::Exists($inner)) {
        foreach ($path in [IO.Directory]::GetFiles($inner)) {
            $name = 'divky/' + [IO.Path]::GetFileName($path)
            if ($name -match $own) { $found += @{ name = $name; path = $path } }
        }
    }
    return $found
}
# The path of a file of the page, or nothing. Only reading may go into the copies.
function Get-Path([string]$name, [bool]$reading) {
    if ($name -match $own) { return [IO.Path]::Combine($here, $name.Replace('/', [string][IO.Path]::DirectorySeparatorChar)) }
    if ($reading -and $name.StartsWith('zalohy/', [StringComparison]::Ordinal)) {
        $rest = $name.Substring(7)
        $copy = $rest.Split('/')[0]
        if ($copy -notmatch $daily -and $copy -notmatch $extra) { return $null }
        if ($rest -eq $copy) { return [IO.Path]::Combine($copies, $copy) }
        $inside = $rest.Substring($copy.Length + 1)
        if ($inside -match $own) { return [IO.Path]::Combine($copies, $copy, $inside.Replace('/', [string][IO.Path]::DirectorySeparatorChar)) }
    }
    return $null
}
# A copy of everything: before the first change of each day, and before something is deleted or replaced. Ten of each stay.
function Save-Copy([bool]$now) {
    $files = @(Get-Files $here)
    # the very first save is not a state worth keeping until prompty.json is there
    if (-not $files.Count -or (-not $now -and -not [IO.File]::Exists($main))) { return }
    $name = [DateTime]::Now.ToString('yyyy-MM-dd')
    if ($now) { $name = [DateTime]::Now.ToString('yyyy-MM-dd-HHmmss-fff') }
    $target = [IO.Path]::Combine($copies, $name)
    if ([IO.Directory]::Exists($target)) { return }
    $half = [IO.Path]::Combine($copies, 'rozdelane')
    if ([IO.Directory]::Exists($half)) { [IO.Directory]::Delete($half, $true) }
    [void][IO.Directory]::CreateDirectory([IO.Path]::Combine($half, 'divky'))
    foreach ($one in $files) { [IO.File]::Copy($one.path, [IO.Path]::Combine($half, $one.name.Replace('/', [string][IO.Path]::DirectorySeparatorChar))) }
    [IO.Directory]::Move($half, $target)
    foreach ($pattern in @($daily, $extra)) {
        foreach ($old in @(Get-Copies $pattern | Select-Object -Skip $keep)) {
            $path = [IO.Path]::Combine($copies, $old)
            if ([IO.Directory]::Exists($path)) { [IO.Directory]::Delete($path, $true) } else { [IO.File]::Delete($path) }
        }
    }
}
# First a whole new file, then one step that puts it in the place of the old one: a power cut leaves one or the other.
function Write-Safely([string]$path, [byte[]]$bytes) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    $temp = $path + '.tmp'
    $stream = New-Object IO.FileStream $temp, ([IO.FileMode]::Create), ([IO.FileAccess]::Write)
    try { $stream.Write($bytes, 0, $bytes.Length); $stream.Flush($true) } finally { $stream.Dispose() }
    if ([IO.File]::Exists($path)) { [IO.File]::Replace($temp, $path, [NullString]::Value) }
    else { [IO.File]::Move($temp, $path) }
}
function Send-Json($context, $value) {
    Send-Bytes $context 200 'application/json; charset=utf-8' ([Text.Encoding]::UTF8.GetBytes((ConvertTo-Json -Compress -Depth 4 -InputObject $value)))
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
    $name = [Uri]::UnescapeDataString([string]$request.Headers['X-Name'])
    if ($what -eq 'copies') { Send-Json $context @{ names = @(@(Get-Copies $daily) + @(Get-Copies $extra) | Sort-Object -Descending -Property { $_ -replace '^prompty-|\.json$', '' }) }; return }
    if ($what -eq 'snapshot') { Save-Copy $true; Send-Text $context 200 ''; return }
    if ($what -eq 'aside') {
        if ([IO.File]::Exists($main)) {
            [IO.File]::Move($main, [IO.Path]::Combine($here, 'prompty-poskozene-' + [DateTime]::Now.ToString('yyyyMMdd-HHmmss-fff') + '.json'))
        }
        Send-Text $context 200 ''
        return
    }
    if ($what -eq 'list') {
        $folder = $here
        if ($name) {
            if ($name -notmatch $daily -and $name -notmatch $extra) { Send-Text $context 403 'Not a copy'; return }
            $folder = [IO.Path]::Combine($copies, $name)
        }
        $files = @(Get-Files $folder | ForEach-Object { @{ name = $_.name; version = (Get-Version ([IO.File]::ReadAllBytes($_.path))) } })
        Send-Json $context @{ files = $files }
        return
    }
    $path = Get-Path $name ($what -eq 'read')
    if (-not $path) { Send-Text $context 403 'Not a file of the prompt builder'; return }
    if ($what -eq 'read') {
        if (-not [IO.File]::Exists($path)) { Send-Text $context 404 ''; return }
        $bytes = [IO.File]::ReadAllBytes($path)
        $context.Response.Headers.Add('X-Version', (Get-Version $bytes))
        Send-Bytes $context 200 'application/json; charset=utf-8' $bytes
        return
    }
    $now = 'none'
    if ([IO.File]::Exists($path)) { $now = Get-Version ([IO.File]::ReadAllBytes($path)) }
    if ($now -ne $request.Headers['X-Base']) { Send-Text $context 409 'Changed'; return }
    if ($what -eq 'write') {
        $body = New-Object IO.MemoryStream
        $request.InputStream.CopyTo($body)
        if ($body.Length -ne $request.ContentLength64 -or $body.Length -lt 2) { Send-Text $context 400 'Incomplete'; return }
        Save-Copy $false
        $bytes = $body.ToArray()
        Write-Safely $path $bytes
        $context.Response.Headers.Add('X-Version', (Get-Version $bytes))
        Send-Text $context 200 ''
        return
    }
    if ($what -eq 'rename' -and $now -ne 'none') {
        $to = Get-Path ([Uri]::UnescapeDataString([string]$request.Headers['X-To'])) $false
        if (-not $to -or $to -eq $main -or $path -eq $main) { Send-Text $context 403 'Not a file of a girl'; return }
        if ([IO.File]::Exists($to) -and -not $to.Equals($path, [StringComparison]::OrdinalIgnoreCase)) { Send-Text $context 409 'Exists'; return }
        Save-Copy $false
        [IO.File]::Move($path, $to)
        $context.Response.Headers.Add('X-Version', $now)
        Send-Text $context 200 ''
        return
    }
    if ($what -eq 'remove' -and $now -ne 'none' -and $path -ne $main) {
        Save-Copy $true
        [IO.File]::Delete($path)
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
