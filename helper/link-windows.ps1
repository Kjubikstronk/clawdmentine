# Links Claude Code on Windows to Clawdmentine, or unlinks it.
#
# The easy way is to copy the one-line command from Clawdmentine's own web page.
# By hand:  powershell -ExecutionPolicy Bypass -File link-windows.ps1
#
# It edits the Claude Code settings file in your user folder, and saves a backup
# next to it first. Your other settings and hooks are kept. It also adds a small
# Claude Code plugin, .claude\skills\clawdmentine, which sends the usage limits.
# That works in the Claude desktop app as well as in the terminal.
param([string]$Address = $ClawdmentineAddress, [switch]$Remove = [bool]$ClawdmentineRemove)

function Invoke-ClawdmentineLink([string]$Address, [bool]$Remove) {
  $ErrorActionPreference = 'Stop'
  $mark = '/clawdmentine/event\?e='
  $dir = $env:CLAUDE_CONFIG_DIR
  if (-not $dir) { $dir = Join-Path $HOME '.claude' }
  $file = Join-Path $dir 'settings.json'

  if (-not $Remove) {
    if (-not $Address) { $Address = Read-Host 'Address on Clawdmentine''s screen, for example 192.168.1.50' }
    $Address = $Address.Trim().TrimEnd('/') -replace '^https?://', ''
    $bare = $Address -replace ':\d+$', ''
    if ($Address -notmatch '^[A-Za-z0-9][A-Za-z0-9.\-]*(:\d+)?$') { Write-Host "That is not an address: $Address"; return }
    $base = "http://$Address"
    # Every message names the device it is for, so if the router later gives this
    # address to another Clawdmentine, that one ignores them.
    $id = "$(& curl.exe -s --connect-timeout 2 -m 4 --noproxy $bare "$base/clawdmentine/id")"
    if ($id -notmatch '^[0-9A-F]{4}$') {
      Write-Host "Nothing was changed: Clawdmentine did not answer at $base. Is it on, and on the same WiFi as this PC?"; return
    }
    # Claude Code gives every hook the number of its chat. curl 8.3 and newer can pass
    # it on, so Clawdmentine can tell two chats apart. Older ones send a 0.
    $env:CLAWDMENTINE_TRY = '1'
    $chats = "$(& curl.exe -s --connect-timeout 2 -m 4 --noproxy $bare --variable '%CLAWDMENTINE_TRY' --expand-url "$base/clawdmentine/id?try={{CLAWDMENTINE_TRY}}" 2>$null)" -eq $id
    Remove-Item Env:CLAWDMENTINE_TRY
  }

  $plugin = Join-Path $dir 'skills/clawdmentine'
  $code = Join-Path $plugin 'hooks/register.js'
  $about = Join-Path $plugin '.claude-plugin/plugin.json'
  $list = Join-Path $plugin 'hooks/hooks.json'
  # Ours, also if an earlier try broke off halfway. Files that somebody added stay.
  $ours = ((Test-Path $code) -and ([IO.File]::ReadAllText($code) -match '/clawdmentine/usage')) -or
          ((Test-Path $about) -and ([IO.File]::ReadAllText($about) -match 'Sends your Claude usage to Clawdmentine'))
  if (-not $ours) {
    foreach ($f in (Join-Path $plugin 'SKILL.md'), $about, $list, $code) {
      if ((Test-Path $f) -and (Get-Item $f -Force).Length) { Write-Host "Nothing was changed: $plugin belongs to something else."; return }
    }
  }
  function Remove-Plugin {
    foreach ($f in $code, $list, $about) { if (Test-Path $f) { Remove-Item $f -Force } }
    foreach ($d in (Split-Path $code), (Split-Path $about), $plugin) {
      if ((Test-Path $d) -and -not @(Get-ChildItem $d -Force).Count) { Remove-Item $d -Force }
    }
    if (Test-Path $plugin) { Write-Host "Files that somebody else put into $plugin are still there." }
  }
  # Writes beside the real file first and checks it. Only then does it take the real one's place.
  function Save-Text($path, $text) {
    $fresh = "$path.clawdmentine-$PID"
    try {
      [IO.File]::WriteAllText($fresh, $text, (New-Object Text.UTF8Encoding $false))
      if ([IO.File]::ReadAllText($fresh) -cne $text) { throw "Could not write $path" }
      if (-not (Test-Path $path)) { [IO.File]::Move($fresh, $path) }
      elseif ((Get-Item $path -Force).LinkType) { [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $false)) }  # a link stays a link
      else { [IO.File]::Replace($fresh, $path, [NullString]::Value) }
    } finally { if (Test-Path $fresh) { Remove-Item $fresh -Force } }
  }

  $settings = New-Object PSObject
  if (Test-Path $file) {
    $text = [IO.File]::ReadAllText($file)
    if ($text.Trim()) {
      try { $settings = $text | ConvertFrom-Json }
      catch { Write-Host "Nothing was changed. Windows can't read $file, please fix it first: $($_.Exception.Message)"; return }
      if ($settings -isnot [Management.Automation.PSCustomObject]) { Write-Host "Nothing was changed: $file does not hold settings."; return }
    }
    $backup = "$file.before-clawdmentine-" + (Get-Date -Format 'yyyyMMdd-HHmmss')
    while (Test-Path $backup) { $backup += '-2' }
    Copy-Item $file $backup
    Write-Host "Backup saved: $backup"
    # Linking often must not pile up copies. The first and the newest one stay.
    Get-ChildItem "$file.before-clawdmentine-*" | Sort-Object Name | Select-Object -Skip 1 |
      Where-Object { $_.FullName -ne (Get-Item $backup).FullName } | Remove-Item
  } elseif ($Remove) {
    if (Test-Path $plugin) { Remove-Plugin; Write-Host 'Clawdmentine is unlinked.' }
    else { Write-Host 'Nothing to remove.' }
    return
  }
  else { New-Item -ItemType Directory -Force $dir | Out-Null }

  function Set-Prop($obj, $name, $value) { $obj | Add-Member -NotePropertyName $name -NotePropertyValue $value -Force }

  # Take out anything an earlier run added, and leave every other hook alone.
  $hooks = New-Object PSObject
  if ($settings.PSObject.Properties['hooks'] -and $settings.hooks) {
    foreach ($event in $settings.hooks.PSObject.Properties) {
      $groups = @()
      foreach ($group in @($event.Value)) {
        $all = @($group.hooks)
        $keep = @($all | Where-Object { (@($_.command) + @($_.args) -join ' ') -notmatch $mark })
        if ($keep.Count -eq $all.Count) { $groups += $group }
        elseif ($keep.Count) { Set-Prop $group 'hooks' ([object[]]$keep); $groups += $group }
      }
      if ($groups.Count) { Set-Prop $hooks $event.Name ([object[]]$groups) }
    }
  }
  if (-not $Remove) {
    $other = '^(?!(Read|Edit|Write|NotebookEdit|Bash|PowerShell|Grep|Glob|WebSearch|WebFetch|AskUserQuestion|ExitPlanMode)$)'
    $notAsk = '^(?!(AskUserQuestion|ExitPlanMode)$)'
    $plan = @(
      @('SessionStart', 'start', 'startup|resume|clear|fork'), @('UserPromptSubmit', 'prompt', ''),
      @('PreToolUse', 'read', 'Read'), @('PreToolUse', 'edit', 'Edit|Write|NotebookEdit'),
      @('PreToolUse', 'run', 'Bash|PowerShell'), @('PreToolUse', 'search', 'Grep|Glob|WebSearch|WebFetch'),
      @('PreToolUse', 'tool', $other), @('PreToolUse', 'question', 'AskUserQuestion|ExitPlanMode'),
      @('PostToolUse', 'tooldone', $notAsk), @('PostToolUseFailure', 'tooldone', $notAsk),
      @('PostToolUse', 'answered', 'AskUserQuestion|ExitPlanMode'), @('PostToolUseFailure', 'answered', 'AskUserQuestion|ExitPlanMode'),
      @('PermissionRequest', 'maybe', $notAsk), @('Notification', 'ask', 'permission_prompt|elicitation_dialog'),
      @('Stop', 'done', ''), @('StopFailure', 'error', ''),
      @('PreCompact', 'compact', ''), @('PostCompact', 'compacted', ''),
      @('SubagentStart', 'helper', ''), @('SubagentStop', 'helperdone', ''),
      @('Interrupt', 'idle', ''), @('SessionEnd', 'end', ''))
    foreach ($p in $plan) {
      $wait = '3'
      if ($p[0] -in 'Interrupt', 'SessionEnd') { $wait = '1' }
      $url = "$base/clawdmentine/event?e=$($p[1])&id=$id&s="
      if ($chats) { $send = @('--variable', '%CLAUDE_CODE_SESSION_ID', '--expand-url', ($url + '{{CLAUDE_CODE_SESSION_ID}}')) }
      else { $send = @($url + '0') }
      $hook = [ordered]@{ type = 'command'; command = 'curl.exe'
        args = [object[]](@('-s', '-o', 'NUL', '--noproxy', $bare, '--connect-timeout', '1', '-m', $wait) + $send); timeout = 5 }
      if ($wait -eq '3') { $hook['async'] = $true }
      $group = [ordered]@{}
      if ($p[2]) { $group['matcher'] = $p[2] }
      $group['hooks'] = [object[]]@([PSCustomObject]$hook)
      $old = @()
      if ($hooks.PSObject.Properties[$p[0]]) { $old = @($hooks.($p[0])) }
      Set-Prop $hooks $p[0] ([object[]]($old + [PSCustomObject]$group))
    }
  }

  if (@($hooks.PSObject.Properties).Count) { Set-Prop $settings 'hooks' $hooks }
  elseif ($settings.PSObject.Properties['hooks']) { $settings.PSObject.Properties.Remove('hooks') }
  $json = ConvertTo-Json $settings -Depth 50
  $null = $json | ConvertFrom-Json   # never write something unreadable

  if ($Remove) {
    Save-Text $file $json
    Remove-Plugin
    Write-Host 'Clawdmentine is unlinked. Start a new Claude Code session to finish.'
    Write-Host "The backups of your settings are still there. Delete them if you like: $file.before-clawdmentine-*"
    return
  }
  $js = @'
// Sends your Claude usage limits and how full the chat is to Clawdmentine on your
// own WiFi, and nothing else.
const url = 'http://ADDRESS/clawdmentine/usage?id=DEVICE'
export function register(on) {
  on('session.measure', async ($, e, next) => {
    const body = {}
    for (const l of e.rateLimits) {
      if (l.kind === 'five_hour' || l.kind === 'seven_day')
        body[l.kind] = { used: l.percentUsed, resets: Math.floor(Date.parse(l.resetsAt) / 1000) || 0 }
    }
    if (e.context.percent !== undefined) body.context = e.context.percent
    if (Object.keys(body).length) {
      // Not awaited, so Claude never waits for a Clawdmentine that is off.
      $.http.fetch(url, { method: 'POST', body: JSON.stringify(body), timeoutMs: 3000 }).catch(() => {})
    }
    return next(e)
  })
}
'@
  New-Item -ItemType Directory -Force (Join-Path $plugin '.claude-plugin'), (Join-Path $plugin 'hooks') | Out-Null
  Save-Text $about ('{"name": "clawdmentine", "version": "1.0.0", "description": "Sends your Claude usage to Clawdmentine"}')
  Save-Text $list ('{"modules": ["./register.js"]}')
  Save-Text $code ($js.Replace('ADDRESS', $Address).Replace('DEVICE', $id) + "`n")
  Save-Text $file $json   # last, so a try that broke off never looks finished
  Write-Host 'Linked! Start a new Claude Code session on this computer and say hi.'
  Write-Host 'In the Claude desktop app, that is a new local session in the Code tab.'
  # Clawdmentine shows heart eyes and forgets any "my address changed" warning.
  & curl.exe -sf --connect-timeout 2 -m 4 --noproxy $bare -o NUL "$base/clawdmentine/linked?id=$id"
  if ($LASTEXITCODE) { Write-Host 'Your settings are saved, but Clawdmentine stopped answering. Check that it is still on.' }
}
Invoke-ClawdmentineLink $Address ([bool]$Remove)
