# OCR Pedalboard Builder - one window for the OCR Pedalboard: Windows builds (one plug-in at a time, low CPU),
# installers (one per plug-in + the master bundle with the license-key page), the Mac cloud build and licensing.
# Launched by OCR-Pedalboard-Builder.bat in the project folder. Windows PowerShell 5.1 - nothing to install.

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

# Windows dark mode for the bits WinForms draws natively (scrollbars, title bar). Harmless on older Windows.
try {
    Add-Type -Namespace OcrUi -Name Dark -MemberDefinition @"
[System.Runtime.InteropServices.DllImport("uxtheme.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
public static extern int SetWindowTheme(System.IntPtr hwnd, string app, string idList);
[System.Runtime.InteropServices.DllImport("dwmapi.dll")]
public static extern int DwmSetWindowAttribute(System.IntPtr hwnd, int attr, ref int value, int size);
"@ -ErrorAction Stop
} catch { }
function Set-DarkScrollbars($ctrl) { try { [void][OcrUi.Dark]::SetWindowTheme($ctrl.Handle, "DarkMode_Explorer", $null) } catch { } }
function Set-DarkTitleBar($frm) {
    try { $on = 1; [void][OcrUi.Dark]::DwmSetWindowAttribute($frm.Handle, 20, [ref]$on, 4); [void][OcrUi.Dark]::DwmSetWindowAttribute($frm.Handle, 19, [ref]$on, 4) } catch { }
}

$Root  = Split-Path -Parent $PSScriptRoot
$Tools = $PSScriptRoot
$LogDir = Join-Path $Root "build-logs"
if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Path $LogDir | Out-Null }

# =====================================================================================================
#  Skin - the OCR hardware look of the plug-ins (graphite, brushed panels, screws, purple neon, keycaps)
#  (the c* names are also used by the LICENSE SETUP window)
# =====================================================================================================
function RGB([int]$r, [int]$g, [int]$b) { return [System.Drawing.Color]::FromArgb($r, $g, $b) }
function ARGB([int]$a, [System.Drawing.Color]$c) { return [System.Drawing.Color]::FromArgb($a, $c.R, $c.G, $c.B) }
$cBlack   = RGB 11 10 13
$cPanel   = RGB 24 21 29
$cEdge    = RGB 58 46 76
$cDeep    = RGB 74 20 140
$cPurple  = RGB 140 70 230
$cGlow    = RGB 199 125 255
$cText    = RGB 236 228 250
$cDim     = RGB 146 132 170
$cGood    = RGB 125 255 176
$cBad     = RGB 255 122 154
$cScreen  = RGB 8 7 10
$cCardTop = RGB 36 33 41
$cCardBot = RGB 18 16 22
$cKeyTop  = RGB 52 49 58
$cKeyBot  = RGB 26 24 30

# Brand fonts (Barlow Semi Condensed, embedded in the plug-ins too). Drawn with GDI+ so private fonts work.
$script:fontKeep = @()
function Get-BrandFont([string]$file, [single]$size, [string]$want = "Regular") {
    try {
        $pfc = New-Object System.Drawing.Text.PrivateFontCollection
        $pfc.AddFontFile((Join-Path $Root "assets\fonts\$file"))
        $script:fontKeep += $pfc
        $fam = $pfc.Families[0]
        foreach ($st in @($want, "Regular", "Bold", "Italic", "Bold, Italic")) {
            $style = [System.Drawing.FontStyle]$st
            if ($fam.IsStyleAvailable($style)) { return New-Object System.Drawing.Font($fam, $size, $style, [System.Drawing.GraphicsUnit]::Point) }
        }
    } catch { }
    return New-Object System.Drawing.Font("Segoe UI", $size, [System.Drawing.FontStyle]::Bold)
}
$fTitle  = Get-BrandFont "BarlowSemiCondensed-BlackItalic.ttf" 30 "Italic"
$fPlate  = Get-BrandFont "BarlowSemiCondensed-Black.ttf" 9.5
$fKey    = Get-BrandFont "BarlowSemiCondensed-SemiBold.ttf" 10.5
$fKeyBig = Get-BrandFont "BarlowSemiCondensed-Bold.ttf" 12.5
$fLabel  = Get-BrandFont "BarlowSemiCondensed-Bold.ttf" 9.5
$fRow    = Get-BrandFont "BarlowSemiCondensed-SemiBold.ttf" 10.5
$fSmall  = Get-BrandFont "BarlowSemiCondensed-Medium.ttf" 9.5

function Set-DoubleBuffered($ctrl) {
    $p = $ctrl.GetType().GetProperty("DoubleBuffered", [System.Reflection.BindingFlags]"NonPublic,Instance")
    if ($p) { $p.SetValue($ctrl, $true, $null) }
}

function New-RoundPath([single]$x, [single]$y, [single]$w, [single]$h, [single]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $r * 2
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

function Draw-Screw($g, [single]$cx, [single]$cy) {
    $r = 3.6
    $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.RectangleF(($cx - $r), ($cy - $r), ($r * 2), ($r * 2))), (RGB 200 198 194), (RGB 52 51 49), 45)
    $g.FillEllipse((New-Object System.Drawing.SolidBrush((ARGB 200 ([System.Drawing.Color]::Black)))), ($cx - $r - 0.5), ($cy - $r + 0.6), ($r * 2 + 1), ($r * 2 + 1))
    $g.FillEllipse($b, ($cx - $r), ($cy - $r), ($r * 2), ($r * 2))
    $pen = New-Object System.Drawing.Pen((RGB 30 30 30), 1.1)
    $g.DrawLine($pen, ($cx - 2.2), ($cy - 2.2), ($cx + 2.2), ($cy + 2.2))
    $g.DrawLine($pen, ($cx - 2.2), ($cy + 2.2), ($cx + 2.2), ($cy - 2.2))
}

# A machined module panel: brushed gradient face, rim, four screws, engraved title plate with a neon rule.
function Draw-Card($g, [int]$w, [int]$h, [string]$title) {
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    if ($w -lt 20 -or $h -lt 20) { return }
    $path = New-RoundPath 0.5 0.5 ($w - 1.5) ($h - 1.5) 8
    $face = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(0, 0, $w, $h)), $cCardTop, $cCardBot, 90)
    $g.FillPath($face, $path)
    # brushing
    $rnd = New-Object System.Random(($w * 7 + $h))
    for ($yy = 3; $yy -lt $h - 3; $yy += 2) {
        $a = $rnd.Next(4, 14)
        $pen = New-Object System.Drawing.Pen((ARGB $a ([System.Drawing.Color]::White)), 1)
        $x0 = $rnd.Next(4, [Math]::Max(5, [int]($w / 2)))
        $g.DrawLine($pen, $x0, $yy, [Math]::Min($w - 5, $x0 + $rnd.Next(40, [Math]::Max(41, $w))), $yy)
    }
    $g.DrawPath((New-Object System.Drawing.Pen($cEdge, 1)), $path)
    $g.DrawLine((New-Object System.Drawing.Pen((ARGB 30 ([System.Drawing.Color]::White)), 1)), 9, 1.5, ($w - 9), 1.5)
    Draw-Screw $g 8 8
    Draw-Screw $g ($w - 9) 8
    Draw-Screw $g 8 ($h - 9)
    Draw-Screw $g ($w - 9) ($h - 9)
    if ($title) {
        $t = $title.ToUpper()
        $sz = $g.MeasureString($t, $fPlate)
        $pw = [single]($sz.Width + 16)
        $plate = New-RoundPath 18 8 $pw 21 3
        $g.FillPath((New-Object System.Drawing.SolidBrush($cScreen)), $plate)
        $g.DrawPath((New-Object System.Drawing.Pen((ARGB 40 ([System.Drawing.Color]::White)), 1)), $plate)
        $glow = New-Object System.Drawing.SolidBrush((ARGB 70 $cGlow))
        $g.DrawString($t, $fPlate, $glow, 26.5, 10.5)
        $g.DrawString($t, $fPlate, (New-Object System.Drawing.SolidBrush($cGlow)), 26, 10)
        $x0 = [single](18 + $pw + 10); $x1 = [single]($w - 22)
        if ($x1 -gt $x0 + 10) {
            $rule = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.RectangleF($x0, 17, ($x1 - $x0), 3)), (ARGB 170 $cPurple), (ARGB 0 $cPurple), 0)
            $g.FillRectangle($rule, $x0, 18, ($x1 - $x0), 1.4)
        }
    }
}

function New-Card($parent, [string]$title, [int]$x, [int]$y, [int]$w, [int]$h) {
    $p = New-Object System.Windows.Forms.Panel
    $p.Location = New-Object System.Drawing.Point($x, $y)
    $p.Size = New-Object System.Drawing.Size($w, $h)
    $p.BackColor = $cBlack
    $p.Tag = $title
    Set-DoubleBuffered $p
    $p.Add_Paint({ param($s, $e) Draw-Card $e.Graphics $s.Width $s.Height ([string]$s.Tag) })
    $p.Add_Resize({ $this.Invalidate() })
    $parent.Controls.Add($p)
    return $p
}

# Keycap button with an LED: normal / primary (lit purple) / big / stop (red)
$script:buttons = @()
function Draw-Key($g, $b) {
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $st = $b.Tag
    $w = $b.Width; $h = $b.Height
    $down = [bool]$st.down; $hover = [bool]$st.hover -and $b.Enabled
    $off = $(if ($down) { 1 } else { 0 })
    # well + shadow
    $well = New-RoundPath 0.5 1.5 ($w - 1.5) ($h - 2.5) 5
    $g.FillPath((New-Object System.Drawing.SolidBrush((ARGB 230 ([System.Drawing.Color]::Black)))), $well)
    $cap = New-RoundPath 1.5 (1 + $off) ($w - 3.5) ($h - 4) 4
    $top = $cKeyTop; $bot = $cKeyBot
    if ($st.kind -eq "primary" -or $st.kind -eq "big") { $top = RGB 84 40 140; $bot = RGB 38 16 70 }
    if ($hover) { $top = [System.Windows.Forms.ControlPaint]::Light($top, 0.25) }
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(0, 0, $w, $h)), $top, $bot, 90)
    $g.FillPath($brush, $cap)
    $edge = $(if ($hover) { $cGlow } elseif ($st.kind -eq "primary" -or $st.kind -eq "big") { ARGB 200 $cPurple } elseif ($st.kind -eq "stop") { ARGB 160 $cBad } else { ARGB 255 $cEdge })
    $g.DrawPath((New-Object System.Drawing.Pen($edge, 1)), $cap)
    $g.DrawLine((New-Object System.Drawing.Pen((ARGB 40 ([System.Drawing.Color]::White)), 1)), 6, (2 + $off), ($w - 7), (2 + $off))
    # LED
    $lit = ($st.kind -eq "primary" -or $st.kind -eq "big" -or $hover) -and $b.Enabled
    $ledCol = $(if ($st.kind -eq "stop") { $cBad } else { $cGlow })
    $text = $b.Text
    $font = $(if ($st.kind -eq "big") { $fKeyBig } else { $fKey })
    $alpha = $(if ($b.Enabled) { 255 } else { 90 })
    $txtCol = $(if ($st.kind -eq "stop") { $cBad } else { $cText })
    if ($st.kind -eq "big") {
        $sf = New-Object System.Drawing.StringFormat
        $sf.Alignment = "Center"; $sf.LineAlignment = "Center"
        $g.DrawString($text, $font, (New-Object System.Drawing.SolidBrush((ARGB ([int]($alpha * 0.35)) $cGlow))), (New-Object System.Drawing.RectangleF(0.6, (0.6 + $off), $w, $h)), $sf)
        $g.DrawString($text, $font, (New-Object System.Drawing.SolidBrush((ARGB $alpha $cText))), (New-Object System.Drawing.RectangleF(0, $off, $w, $h)), $sf)
        return
    }
    $cy = [single]($h / 2 + $off - 0.5)
    if ($lit) { $g.FillEllipse((New-Object System.Drawing.SolidBrush((ARGB 70 $ledCol))), 7.5, ($cy - 6.5), 13, 13) }
    $g.FillEllipse((New-Object System.Drawing.SolidBrush($(if ($lit) { $ledCol } else { ARGB 255 (RGB 46 30 60) }))), 11, ($cy - 3), 6, 6)
    $sf2 = New-Object System.Drawing.StringFormat
    $sf2.LineAlignment = "Center"; $sf2.Trimming = "EllipsisCharacter"; $sf2.FormatFlags = "NoWrap"
    $g.DrawString($text, $font, (New-Object System.Drawing.SolidBrush((ARGB $alpha $txtCol))), (New-Object System.Drawing.RectangleF(24, $off, ($w - 30), $h)), $sf2)
}

function New-Key($parent, [string]$text, [int]$x, [int]$y, [int]$w, [scriptblock]$onClick, [string]$kind = "normal", [int]$h = 34, [string]$tip = "") {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $text
    $b.Location = New-Object System.Drawing.Point($x, $y)
    $b.Size = New-Object System.Drawing.Size($w, $h)
    $b.FlatStyle = "Flat"
    $b.FlatAppearance.BorderSize = 0
    $b.FlatAppearance.MouseOverBackColor = $cCardBot
    $b.FlatAppearance.MouseDownBackColor = $cCardBot
    $b.BackColor = $cCardBot
    $b.ForeColor = $cCardBot
    $b.Cursor = [System.Windows.Forms.Cursors]::Hand
    $b.Tag = @{ kind = $kind; hover = $false; down = $false }
    Set-DoubleBuffered $b
    $b.Add_MouseEnter({ $this.Tag.hover = $true; $this.Invalidate() })
    $b.Add_MouseLeave({ $this.Tag.hover = $false; $this.Tag.down = $false; $this.Invalidate() })
    $b.Add_MouseDown({ $this.Tag.down = $true; $this.Invalidate() })
    $b.Add_MouseUp({ $this.Tag.down = $false; $this.Invalidate() })
    $b.Add_EnabledChanged({ $this.Invalidate() })
    $b.Add_Paint({ param($s, $e) Draw-Key $e.Graphics $s })
    # Keys only react to a real mouse click on them. When a job starts every key except STOP is disabled, and
    # Windows then hands the keyboard focus to STOP - so a stray Space / Enter press used to "click" STOP and
    # kill the build. No focus, and a keyboard "click" (mouse not on the key) is ignored.
    $b.TabStop = $false
    $b.Tag.action = $onClick
    $b.Add_Click({
        $pt = $this.PointToClient([System.Windows.Forms.Cursor]::Position)
        if (-not $this.ClientRectangle.Contains($pt)) { return }
        & $this.Tag.action
    })
    if ($tip) { $script:tips.SetToolTip($b, $tip) }
    $parent.Controls.Add($b)
    if ($kind -ne "stop") { $script:buttons += $b }
    return $b
}

function New-Text($parent, [string]$text, [int]$x, [int]$y, [int]$w, [int]$h, $color, $font = $fLabel) {
    $l = New-Object System.Windows.Forms.Label
    $l.UseCompatibleTextRendering = $true      # GDI+ text: needed for the embedded brand font
    $l.Text = $text
    $l.Location = New-Object System.Drawing.Point($x, $y)
    $l.Size = New-Object System.Drawing.Size($w, $h)
    $l.ForeColor = $color
    $l.BackColor = [System.Drawing.Color]::Transparent
    $l.Font = $font
    $parent.Controls.Add($l)
    return $l
}

$script:tips = New-Object System.Windows.Forms.ToolTip
$script:tips.InitialDelay = 400

# =====================================================================================================
#  Window: header / [actions | plug-ins | build log] / status bar.  Every column scrolls or stretches.
# =====================================================================================================
$form = New-Object System.Windows.Forms.Form
$form.Text = "OCR Audio - FX Builder"
$form.Size = New-Object System.Drawing.Size(1320, 900)
$form.MinimumSize = New-Object System.Drawing.Size(1040, 620)
$form.StartPosition = "CenterScreen"
$form.BackColor = $cBlack
$form.ForeColor = $cText
$form.Font = New-Object System.Drawing.Font("Segoe UI", 9.5)
$icoPath = Join-Path $Root "installer\windows\ocr.ico"
if (Test-Path $icoPath) { try { $form.Icon = New-Object System.Drawing.Icon($icoPath) } catch { } }
Set-DoubleBuffered $form

# ---- log card (dock fill) - added first so it takes what's left after the columns
$logHost = New-Object System.Windows.Forms.Panel
$logHost.Dock = "Fill"
$logHost.Padding = New-Object System.Windows.Forms.Padding(4, 12, 12, 8)
$logHost.BackColor = $cBlack
$form.Controls.Add($logHost)
$logCard = New-Card $logHost "Build log" 0 0 400 400
$logCard.Dock = "Fill"
$log = New-Object System.Windows.Forms.TextBox
$log.Multiline = $true
$log.ReadOnly = $true
$log.ScrollBars = "Vertical"
$log.WordWrap = $true
$log.BackColor = $cScreen
$log.ForeColor = RGB 214 196 255
$log.BorderStyle = "None"
$log.Font = New-Object System.Drawing.Font("Consolas", 9.5)
$logCard.Controls.Add($log)
function Layout-Log { $log.SetBounds(16, 40, [Math]::Max(50, $logCard.Width - 30), [Math]::Max(50, $logCard.Height - 54)) }
$logCard.Add_Resize({ Layout-Log })

# ---- plug-ins column
$midHost = New-Object System.Windows.Forms.Panel
$midHost.Dock = "Left"
$midHost.Width = 300
$midHost.Padding = New-Object System.Windows.Forms.Padding(4, 12, 4, 8)
$midHost.BackColor = $cBlack
$form.Controls.Add($midHost)
$midCard = New-Card $midHost "Plug-ins  -  tick to build / package" 0 0 280 400
$midCard.Dock = "Fill"

# ---- actions column (scrolls when the window is short)
$left = New-Object System.Windows.Forms.Panel
$left.Dock = "Left"
$left.Width = 352
$left.AutoScroll = $true
$left.BackColor = $cBlack
Set-DoubleBuffered $left
$form.Controls.Add($left)

# ---- header
$header = New-Object System.Windows.Forms.Panel
$header.Dock = "Top"
$header.Height = 84
$header.BackColor = $cBlack
Set-DoubleBuffered $header
$crownPath = Join-Path $Root "assets\ocr_crown_purple.png"
$script:crown = $null
if (Test-Path $crownPath) { try { $script:crown = [System.Drawing.Image]::FromFile($crownPath) } catch { } }
$header.Add_Paint({
    param($s, $e)
    $g = $e.Graphics
    $g.SmoothingMode = "AntiAlias"; $g.TextRenderingHint = "AntiAliasGridFit"; $g.InterpolationMode = "HighQualityBicubic"
    $w = $s.Width; $h = $s.Height
    $g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(0, 0, $w, $h)), (RGB 30 27 34), (RGB 7 6 9), 90)), 0, 0, $w, $h)
    $g.DrawLine((New-Object System.Drawing.Pen((ARGB 18 ([System.Drawing.Color]::White)), 1)), 0, 1, $w, 1)
    if ($script:crown) {
        $g.DrawImage($script:crown, 16, 10, 62, 62)
    }
    $chrome = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(0, 10, 300, 44)), (RGB 255 251 244), (RGB 120 112 128), 90)
    $g.DrawString("PEDALBOARD", $fTitle, (New-Object System.Drawing.SolidBrush((ARGB 160 ([System.Drawing.Color]::Black)))), 88, 9)
    $g.DrawString("PEDALBOARD", $fTitle, $chrome, 86, 6)
    $g.DrawString("OCR AUDIO   |   BUILDER   |   30 PEDALS   |   INSTALLERS   |   CLOUD   |   LICENSING", $fLabel, (New-Object System.Drawing.SolidBrush($cDim)), 90, 55)
    # neon tube along the bottom
    for ($i = 3; $i -ge 1; $i--) {
        $g.DrawLine((New-Object System.Drawing.Pen((ARGB (30 * (4 - $i)) $cPurple), ($i * 2))), 0, ($h - 2), $w, ($h - 2))
    }
    $g.DrawLine((New-Object System.Drawing.Pen((RGB 222 190 255), 1)), 0, ($h - 2), $w, ($h - 2))
})
$header.Add_Resize({ $this.Invalidate() })
$form.Controls.Add($header)

# ---- status bar with a neon activity bar
$statusBar = New-Object System.Windows.Forms.Panel
$statusBar.Dock = "Bottom"
$statusBar.Height = 30
$statusBar.BackColor = RGB 8 7 10
$form.Controls.Add($statusBar)
$status = New-Text $statusBar "Ready." 14 6 700 20 $cDim $fLabel
$status.Anchor = "Left, Top"
$activity = New-Object System.Windows.Forms.Panel
$activity.Size = New-Object System.Drawing.Size(220, 8)
$statusBar.Add_Resize({ $activity.Location = New-Object System.Drawing.Point(($statusBar.Width - 236), 11) })
$activity.BackColor = RGB 20 16 26
Set-DoubleBuffered $activity
$statusBar.Controls.Add($activity)
$script:busy = $false
$script:phase = 0
$activity.Add_Paint({
    param($s, $e)
    if (-not $script:busy) { return }
    $g = $e.Graphics
    $x = ($script:phase % ($s.Width + 60)) - 60
    $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle($x, 0, 61, $s.Height)), (ARGB 0 $cGlow), $cGlow, 0)
    $b.SetSigmaBellShape(0.5)
    $g.FillRectangle($b, $x, 0, 60, $s.Height)
})
$anim = New-Object System.Windows.Forms.Timer
$anim.Interval = 30
$anim.Add_Tick({ $script:phase += 6; $activity.Invalidate() })

function Write-Log([string]$text) {
    $log.AppendText(($text -replace "`r?`n", "`r`n"))
}

# =====================================================================================================
#  Job runner: runs a .bat hidden at below-normal priority, streams its log into the window
# =====================================================================================================
$script:job = $null
$script:logFile = $null
$script:logPos = 0
$script:afterJob = $null

function Set-Busy([bool]$busy, [string]$message) {
    foreach ($b in $script:buttons) { $b.Enabled = -not $busy }
    $script:busy = $busy
    if ($busy) { $anim.Start() } else { $anim.Stop(); $activity.Invalidate() }
    $status.Text = $message
    $status.ForeColor = $(if ($message -like "Something went wrong*") { $cBad } elseif ($busy) { $cGlow } else { $cDim })
}

function Read-NewLog {
    if (-not $script:logFile -or -not (Test-Path $script:logFile)) { return }
    try {
        $fs = [System.IO.File]::Open($script:logFile, 'Open', 'Read', 'ReadWrite')
        $fs.Seek($script:logPos, 'Begin') | Out-Null
        $reader = New-Object System.IO.StreamReader($fs, [System.Text.Encoding]::Default)
        $new = $reader.ReadToEnd()
        $script:logPos = $fs.Position
        $reader.Close()
        if ($new.Length -gt 0) { Write-Log $new }
    } catch { }
}

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 300
$timer.Add_Tick({
    Read-NewLog
    if ($script:job -and $script:job.HasExited) {
        Start-Sleep -Milliseconds 200
        Read-NewLog
        $code = $script:job.ExitCode
        $script:job = $null
        $timer.Stop()
        if ($code -eq 0) {
            Write-Log "`r`n--- Finished OK ---`r`n`r`n"
            Set-Busy $false "Done."
        } else {
            Write-Log "`r`n--- Finished with errors (code $code) ---`r`n`r`n"
            Set-Busy $false "Something went wrong - see the build log."
        }
        if ($script:afterJob) { & $script:afterJob; $script:afterJob = $null }
    }
})

# Installers only get the LICENSE KEY page when the plug-ins actually check a license: License Setup applied
# (public key in the header) AND a RELEASE build made after that. Explain and fix it before building.
function Confirm-LicensePage([string]$what, [bool]$buildsRelease) {
    if ((Get-HeaderState) -notmatch '^[0-9a-fA-F]+$') {
        $a = [System.Windows.Forms.MessageBox]::Show("Licensing is OFF, so the $what will have NO license key page (the plug-ins don't check a license yet).`r`n`r`nTo get the key page:`r`n  1. LICENSE SETUP > Import settings from CompMan > APPLY`r`n  2. Build RELEASE`r`n  3. Build the installer again`r`n`r`nYes = open LICENSE SETUP now`r`nNo = build anyway without the key page", "License key page", "YesNoCancel", "Warning")
        if ($a -eq "Yes") { Show-LicenseSetup; Update-LicStatus; return $false }
        return ($a -eq "No")
    }
    if ($buildsRelease) { return $true }
    $act = Join-Path $Root "dist\Windows\OCRActivate.exe"
    $stale = $false
    if (Test-Path $act) {
        $p = Start-Process -FilePath $act -ArgumentList "--check" -WindowStyle Hidden -PassThru -Wait
        $stale = ($p.ExitCode -eq 2)
    }
    if (-not (Test-Path $act) -or $stale) {
        $why = $(if ($stale) { "Your RELEASE build was made before License Setup was applied, so its plug-ins don't check a license." } else { "There is no RELEASE build yet (only RELEASE builds have the license)." })
        $a = [System.Windows.Forms.MessageBox]::Show("$why`r`n`r`nThe $what needs a RELEASE build to show the license key page.`r`n`r`nYes = build RELEASE of the ticked plug-ins now, then the $what`r`nNo = use what's there (no key page)", "License key page", "YesNoCancel", "Question")
        if ($a -eq "Yes") { $script:releaseFirst = $true; return $true }
        return ($a -eq "No")
    }
    return $true
}

function Start-Step([string]$label, [string]$bat, [string]$arg = "", [bool]$admin = $false) {
    if ($script:job) { return }
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $script:logFile = Join-Path $LogDir "$stamp.log"
    $script:logPos = 0
    New-Item -ItemType File -Path $script:logFile -Force | Out-Null
    Write-Log "=== $label ===`r`n"
    $batPath = Join-Path $Tools $bat
    $cmdLine = "/c `"`"$batPath`" $arg > `"$($script:logFile)`" 2>&1`""
    try {
        if ($admin) {
            $script:job = Start-Process -FilePath "cmd.exe" -ArgumentList $cmdLine -Verb RunAs -WindowStyle Hidden -PassThru
        } else {
            $script:job = Start-Process -FilePath "cmd.exe" -ArgumentList $cmdLine -WorkingDirectory $Root -WindowStyle Hidden -PassThru
        }
    } catch {
        Write-Log "Could not start: $($_.Exception.Message)`r`n"
        return
    }
    try { $script:job.PriorityClass = 'BelowNormal' } catch { }   # the compilers inherit it: the laptop stays responsive
    Set-Busy $true "$label ..."
    $timer.Start()
}

# =====================================================================================================
#  Plug-in list (plugins.json) - what every build / installer / cloud button works on
# =====================================================================================================
$PluginsJson = Join-Path $Root "plugins.json"
$SelFile = Join-Path $LogDir "selected-plugins.txt"
$script:cfg = Get-Content -Raw $PluginsJson | ConvertFrom-Json
$script:checks = @()

function Save-PluginsJson {
    # UTF-8 without BOM: CMake's JSON reader doesn't accept a BOM
    [System.IO.File]::WriteAllText($PluginsJson, ($script:cfg | ConvertTo-Json -Depth 6), (New-Object System.Text.UTF8Encoding($false)))
}

$rows = New-Object System.Windows.Forms.Panel
$rows.AutoScroll = $true
$rows.BackColor = $cScreen
Set-DoubleBuffered $rows
$midCard.Controls.Add($rows)
$selStatus = New-Text $midCard "" 16 0 240 20 $cGood $fLabel

function Draw-Row($g, $cb) {
    $g.SmoothingMode = "AntiAlias"; $g.TextRenderingHint = "AntiAliasGridFit"
    $w = $cb.Width; $h = $cb.Height
    $hover = [bool]$cb.Tag.hover
    $g.Clear($(if ($hover) { RGB 26 20 34 } else { $cScreen }))
    $cy = [single]($h / 2)
    if ($cb.Checked) {
        $g.FillEllipse((New-Object System.Drawing.SolidBrush((ARGB 60 $cGlow))), 6, ($cy - 7), 14, 14)
        $g.FillEllipse((New-Object System.Drawing.SolidBrush($cGlow)), 9.5, ($cy - 3.5), 7, 7)
    } else {
        $g.DrawEllipse((New-Object System.Drawing.Pen((RGB 70 56 90), 1.2)), 9.5, ($cy - 3.5), 7, 7)
    }
    $p = $cb.Tag.plugin
    $num = "{0:D2}" -f [int]$p.number
    $name = ([string]$p.name) -replace '^OCR ', ''
    $sf = New-Object System.Drawing.StringFormat
    $sf.LineAlignment = "Center"; $sf.FormatFlags = "NoWrap"
    $g.DrawString($num, $fSmall, (New-Object System.Drawing.SolidBrush($cDim)), (New-Object System.Drawing.RectangleF(24, 0, 24, $h)), $sf)
    $g.DrawString($name, $fRow, (New-Object System.Drawing.SolidBrush($(if ($cb.Checked) { $cText } else { $cDim }))), (New-Object System.Drawing.RectangleF(46, 0, ($w - 100), $h)), $sf)
    $sfr = New-Object System.Drawing.StringFormat
    $sfr.LineAlignment = "Center"; $sfr.Alignment = "Far"
    $g.DrawString("v" + [string]$p.version, $fSmall, (New-Object System.Drawing.SolidBrush((ARGB 200 $cPurple))), (New-Object System.Drawing.RectangleF(0, 0, ($w - 8), $h)), $sfr)
}

function Get-SelectedFolders {
    $out = @()
    foreach ($c in $script:checks) { if ($c.Checked) { $out += [string]$c.Tag.plugin.folder } }
    return $out
}
function Save-Selection {
    $sel = @(Get-SelectedFolders)
    $txt = $(if ($sel.Count -eq $script:checks.Count) { "" } else { $sel -join ";" })
    [System.IO.File]::WriteAllText($SelFile, $txt)
    if ($sel.Count -eq 0) {
        $selStatus.Text = "Nothing ticked = the Pedalboard + its installers"; $selStatus.ForeColor = $cGood
    } elseif ($sel.Count -eq $script:checks.Count) {
        $selStatus.Text = "The Pedalboard + its installers"; $selStatus.ForeColor = $cGood
    } else {
        $selStatus.Text = "$($sel.Count) plug-in(s) ticked"; $selStatus.ForeColor = $cGlow
    }
}

$saved = $(if (Test-Path $SelFile) { (Get-Content -Raw $SelFile).Trim() } else { "" })
$script:suspendSave = $true
$ry = 4
$order = @("Rack", "Guitar", "Dynamics", "Mastering", "EQ", "Filter", "Distortion", "Saturation", "Reverb", "Delay", "Rhythm", "Modulation", "Spatial", "Pitch Shift")
$order += @($script:cfg.plugins | ForEach-Object { $_.category } | Where-Object { $order -notcontains $_ } | Select-Object -Unique)
$cats = @($order | Where-Object { $c = $_; @($script:cfg.plugins | Where-Object { $_.category -eq $c }).Count -gt 0 })
foreach ($cat in $cats) {
    $hdr = New-Text $rows $cat.ToUpper() 10 $ry 200 18 $cGlow $fPlate
    $hdr.Cursor = [System.Windows.Forms.Cursors]::Hand
    $hdr.Tag = $cat
    $script:tips.SetToolTip($hdr, "Click to tick / untick every $cat plug-in")
    $hdr.Add_Click({
        $c = [string]$this.Tag
        $mine = @($script:checks | Where-Object { $_.Tag.plugin.category -eq $c })
        $allOn = @($mine | Where-Object { $_.Checked }).Count -eq $mine.Count
        $script:suspendSave = $true
        foreach ($m in $mine) { $m.Checked = -not $allOn }
        $script:suspendSave = $false
        Save-Selection
    })
    $ry += 20
    foreach ($p in @($script:cfg.plugins | Where-Object { $_.category -eq $cat })) {
        $cb = New-Object System.Windows.Forms.CheckBox
        $cb.Location = New-Object System.Drawing.Point(2, $ry)
        $cb.Size = New-Object System.Drawing.Size(230, 24)
        $cb.Anchor = "Left, Top, Right"
        $cb.Cursor = [System.Windows.Forms.Cursors]::Hand
        $cb.Tag = @{ plugin = $p; hover = $false }
        $f = [string]$p.folder
        $cb.Checked = ($saved -eq "" -or (";$saved;" -like "*;$f;*"))
        Set-DoubleBuffered $cb
        $cb.Add_Paint({ param($s, $e) Draw-Row $e.Graphics $s })
        $cb.Add_MouseEnter({ $this.Tag.hover = $true; $this.Invalidate() })
        $cb.Add_MouseLeave({ $this.Tag.hover = $false; $this.Invalidate() })
        $cb.Add_CheckedChanged({ $this.Invalidate(); if (-not $script:suspendSave) { Save-Selection } })
        $rows.Controls.Add($cb)
        $script:checks += $cb
        $ry += 25
    }
    $ry += 6
}
$script:suspendSave = $false
Save-Selection

function Set-All([string]$which) {
    $script:suspendSave = $true
    foreach ($c in $script:checks) {
        $c.Checked = $(if ($which -eq "all") { $true } elseif ($which -eq "none") { $false } else { $c.Tag.plugin.category -eq $which })
    }
    $script:suspendSave = $false
    Save-Selection
}
$kAll  = New-Key $midCard "All"  0 0 80 { Set-All "all" }
$kNone = New-Key $midCard "None" 0 0 80 { Set-All "none" }
$kEQ   = New-Key $midCard "EQs"  0 0 80 { Set-All "EQ" } "normal" 34 "Tick only the EQ plug-ins"
$kVer  = New-Key $midCard "Set version of ticked plug-ins..." 0 0 240 {
    $sel = @(Get-SelectedFolders)
    if ($sel.Count -eq 0) { Write-Log "Tick the plug-in(s) first.`r`n"; return }
    Add-Type -AssemblyName Microsoft.VisualBasic
    $v = [Microsoft.VisualBasic.Interaction]::InputBox("New version for $($sel.Count) plug-in(s) (e.g. 1.0.1):", "Plug-in version", "1.0.1")
    if ($v -notmatch '^\d+\.\d+\.\d+$') { if ($v) { Write-Log "Versions look like 1.2.3`r`n" }; return }
    foreach ($p in $script:cfg.plugins) { if ($sel -contains [string]$p.folder) { $p.version = $v } }
    Save-PluginsJson
    foreach ($c in $script:checks) { $c.Invalidate() }
    Write-Log "Version $v set for: $($sel -join ', ')`r`n"
} "normal" 34 "Each plug-in has its own version: update one without touching the others"
$kBundleVer = New-Key $midCard "Set master bundle version..." 0 0 240 {
    Add-Type -AssemblyName Microsoft.VisualBasic
    $v = [Microsoft.VisualBasic.Interaction]::InputBox("Version of the master bundle installer:", "Bundle version", [string]$script:cfg.version)
    if ($v -notmatch '^\d+\.\d+\.\d+$') { return }
    $script:cfg.version = $v
    Save-PluginsJson
    Write-Log "Master bundle version: $v`r`n"
}
function Layout-Mid {
    $w = $midCard.Width; $h = $midCard.Height
    $inner = $w - 32
    $rows.SetBounds(16, 40, $inner, [Math]::Max(60, $h - 40 - 178))
    foreach ($c in $script:checks) { $c.Width = [Math]::Max(120, $rows.ClientSize.Width - 4) }
    $selStatus.SetBounds(16, ($h - 170), $inner, 20)
    $bw = [int](($inner - 12) / 3)
    $kAll.SetBounds(16, ($h - 146), $bw, 30)
    $kNone.SetBounds((22 + $bw), ($h - 146), $bw, 30)
    $kEQ.SetBounds((28 + 2 * $bw), ($h - 146), ($inner - 2 * $bw - 12), 30)
    $kVer.SetBounds(16, ($h - 106), $inner, 30)
    $kBundleVer.SetBounds(16, ($h - 68), $inner, 30)
    $rows.BringToFront()
}
$midCard.Add_Resize({ Layout-Mid })

# =====================================================================================================
#  Actions column
# =====================================================================================================
$cw = 316          # card width
$kw = $cw - 32     # key width inside a card
$cx = 14
$y = 12

# ---- build everything + CPU
$c1 = New-Card $left "Build" $cx $y $cw 160
$big = New-Key $c1 "BUILD EVERYTHING  -  WINDOWS + MAC" 16 40 $kw { Start-Step "BUILD EVERYTHING (Windows release + installers + Mac cloud)" "build-all.bat" "ticked" } "big" 44 "RELEASE build of the ticked plug-ins, their installers, the master bundle, and the Mac cloud build"
New-Text $c1 "CPU WHILE BUILDING" 16 94 $kw 18 $cDim $fLabel | Out-Null
$cpuFile = Join-Path $LogDir "cpu-threads.txt"
$cores = [Environment]::ProcessorCount
$half = [Math]::Max(2, [int]($cores / 2))
$script:cpuValues = @("2", "$half", "0")
$script:cpuNames  = @("Low - 2 cores (laptop stays smooth)", "Medium - $half of $cores cores", "High - all $cores cores (fastest)")
$savedCpu = $(if (Test-Path $cpuFile) { (Get-Content -Raw $cpuFile).Trim() } else { "2" })
$script:cpuIndex = $(if ($savedCpu -eq "0") { 2 } elseif ($savedCpu -eq "$half" -and $half -ne 2) { 1 } else { 0 })
$script:cpuKeys = @()
function Set-Cpu([int]$i, [bool]$announce) {
    $script:cpuIndex = $i
    [System.IO.File]::WriteAllText($cpuFile, $script:cpuValues[$i])
    for ($k = 0; $k -lt $script:cpuKeys.Count; $k++) {
        $script:cpuKeys[$k].Tag.kind = $(if ($k -eq $i) { "primary" } else { "normal" })
        $script:cpuKeys[$k].Invalidate()
    }
    if ($announce) { Write-Log ("CPU while building: " + $script:cpuNames[$i] + "`r`n") }
}
$cpuW = [int](($kw - 12) / 3)
$script:cpuKeys += New-Key $c1 "LOW"  16 114 $cpuW { Set-Cpu 0 $true } "normal" 30 "2 cores - the laptop stays smooth (one plug-in at a time, low priority)"
$script:cpuKeys += New-Key $c1 "MED"  (22 + $cpuW) 114 $cpuW { Set-Cpu 1 $true } "normal" 30 "$half of $cores cores"
$script:cpuKeys += New-Key $c1 "HIGH" (28 + 2 * $cpuW) 114 ($kw - 2 * $cpuW - 12) { Set-Cpu 2 $true } "normal" 30 "All $cores cores - fastest, the laptop will be busy"
Set-Cpu $script:cpuIndex $false
$y += 160 + 10

# ---- windows
$c2 = New-Card $left "Windows  -  one plug-in at a time" $cx $y $cw 204
New-Key $c2 "Check tools"                          16 40  $kw { Start-Step "Checking tools" "check-tools.bat" } | Out-Null
New-Key $c2 "Build DEV  (unlocked, free forever)"  16 80  $kw { Start-Step "Building DEV (unlocked) - one plug-in at a time" "build-windows.bat" "dev" } "primary" 34 "For you while developing: no trial, no license" | Out-Null
New-Key $c2 "Build RELEASE  (trial + license)"     16 120 $kw { Start-Step "Building RELEASE - one plug-in at a time" "build-windows.bat" "release" } "primary" 34 "What customers get: 30-day trial, then the OCRA key" | Out-Null
New-Key $c2 "Install VST3s into Windows"           16 160 $kw { Start-Step "Installing into Common Files\VST3\OCR Audio" "install-windows.bat" "" $true } | Out-Null
$y += 204 + 10

# ---- installers
$c3 = New-Card $left "Installers  -  from the last build" $cx $y $cw 124
New-Key $c3 "Single installers  (one per ticked)"  16 40 $kw {
    $script:releaseFirst = $false
    if (-not (Confirm-LicensePage "single installers" $false)) { return }
    if ($script:releaseFirst) { Start-Step "Release: build ticked plug-ins + their installers" "build-all.bat" "singles" }
    else { Start-Step "Building single installers" "build-installers-windows.bat" "singles" }
} "primary" 34 "OCR-<Plug-in>-<version>-Windows-Setup.exe for each ticked plug-in" | Out-Null
New-Key $c3 "MASTER BUNDLE installer  (+ license)" 16 80 $kw {
    $script:releaseFirst = $false
    if (-not (Confirm-LicensePage "master bundle" $false)) { return }
    if ($script:releaseFirst) { Start-Step "Release: build ticked plug-ins + the master bundle" "build-all.bat" "ticked-bundle" }
    else { Start-Step "Building the master bundle installer" "build-installers-windows.bat" "bundle" }
} "primary" 34 "Every built plug-in in one installer: the customer ticks plug-ins and enters the license key (or skips)" | Out-Null
$y += 124 + 10

# ---- one-click releases
$c4 = New-Card $left "One-click release" $cx $y $cw 124
New-Key $c4 "Release ticked plug-ins" 16 40 $kw { if (Confirm-LicensePage "installers" $true) { Start-Step "Release: build ticked plug-ins + their installers" "build-all.bat" "singles" } } "primary" 34 "Build the ticked plug-ins one at a time, then one installer for each" | Out-Null
New-Key $c4 "Release EVERYTHING" 16 80 $kw {
    $ans = [System.Windows.Forms.MessageBox]::Show("Build the Pedalboard, then its installers?`r`n`r`nTip: the CLOUD buttons do this on GitHub's computers instead of your laptop.", "Release full bundle", "OKCancel", "Question")
    if ($ans -eq "OK" -and (Confirm-LicensePage "master bundle" $true)) { Start-Step "Release: all 61 plug-ins + master bundle + singles" "build-all.bat" "bundle" }
} "primary" 34 "All 61 plug-ins, the master bundle and every single installer" | Out-Null
$y += 124 + 10

# ---- job controls
$c5 = New-Card $left "Job" $cx $y $cw 86
$third = [int](($kw - 12) / 3)
$stop = New-Key $c5 "STOP" 16 40 $third {
    if ($script:job -and -not $script:job.HasExited) {
        $ans = [System.Windows.Forms.MessageBox]::Show("Stop the running job?`r`n`r`nPlug-ins that already finished are kept. Running the same build again later skips straight past them (seconds each) and carries on where it stopped.", "Stop", "YesNo", "Question")
        if ($ans -ne "Yes") { return }
        & taskkill.exe /T /F /PID $script:job.Id | Out-Null
        Write-Log "`r`n--- Stopped. Plug-ins that finished are kept in dist. ---`r`n"
    }
} "stop" 34 "Stop the running job (finished plug-ins are kept)"
New-Key $c5 "Clean" (22 + $third) 40 $third { Start-Step "Cleaning" "build-windows.bat" "clean" } "normal" 34 "Delete the build folders (next build starts fresh)" | Out-Null
New-Key $c5 "Output" (28 + 2 * $third) 40 ($kw - 2 * $third - 12) {
    $d = Join-Path $Root "dist"
    if (-not (Test-Path $d)) { New-Item -ItemType Directory -Path $d | Out-Null }
    Start-Process explorer.exe $d
} "normal" 34 "Open the dist folder" | Out-Null
$y += 86 + 10

# ---- cloud
Remove-Item Env:GH_TOKEN -ErrorAction SilentlyContinue
Remove-Item Env:GITHUB_TOKEN -ErrorAction SilentlyContinue
$c6 = New-Card $left "Cloud  -  Mac on GitHub (Universal, Silicon, Intel)" $cx $y $cw 230
$ghStatus = New-Text $c6 "" 16 38 $kw 20 $cDim $fLabel
function Update-GitHubStatus {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
        $ghStatus.Text = "GitHub CLI missing - install it from cli.github.com"; $ghStatus.ForeColor = $cBad; return
    }
    $login = ""
    try { $env:GH_NO_UPDATE_NOTIFIER = "1"; $login = (& gh api user --jq .login 2>$null | Select-Object -First 1) } catch { }
    if ($login) { $ghStatus.Text = "GitHub: $login  ->  $login/OCR-Pedalboard"; $ghStatus.ForeColor = $cGood }
    else { $ghStatus.Text = "GitHub: not connected - press 1"; $ghStatus.ForeColor = $cBad }
}
$script:connectProc = $null
$connectTimer = New-Object System.Windows.Forms.Timer
$connectTimer.Interval = 1000
$connectTimer.Add_Tick({
    if ($script:connectProc -and $script:connectProc.HasExited) {
        $script:connectProc = $null; $connectTimer.Stop(); Update-GitHubStatus
        Write-Log "Connect window closed. $($ghStatus.Text)`r`n`r`n"
    }
})
New-Key $c6 "1.  Connect GitHub" 16 62 $kw {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
        $ans = [System.Windows.Forms.MessageBox]::Show("The GitHub CLI (gh) isn't installed yet.`r`nOpen the download page?", "GitHub CLI needed", "YesNo", "Information")
        if ($ans -eq "Yes") { Start-Process "https://cli.github.com/" }
        return
    }
    if ($script:connectProc -and -not $script:connectProc.HasExited) { return }
    Write-Log "=== Connect GitHub ===`r`nA separate window opened - log in there (browser or token).`r`n`r`n"
    $batPath = Join-Path $Tools "cloud-setup.bat"
    $script:connectProc = Start-Process -FilePath "cmd.exe" -ArgumentList "/c `"`"$batPath`"`"" -WorkingDirectory $Root -PassThru
    $connectTimer.Start()
} "primary" 34 "Log in / switch account; creates the private repo <you>/OCR-Pedalboard" | Out-Null
New-Key $c6 "2.  Send to cloud and build (ticked)" 16 102 $kw {
    $ans = [System.Windows.Forms.MessageBox]::Show(
        "Which build? (Mac universal + Windows, with the master bundle + single installers)`r`n`r`nYES = RELEASE  (30-day trial + OCR Audio license - for customers)`r`nNO = DEV  (unlocked, free forever - for you)",
        "Cloud build", "YesNoCancel", "Question")
    if ($ans -eq "Yes")    { Start-Step "Cloud RELEASE build" "cloud-build.bat" "release" }
    elseif ($ans -eq "No") { Start-Step "Cloud DEV build" "cloud-build.bat" "dev" }
} "primary" 34 "Uses none of your laptop's CPU" | Out-Null
New-Key $c6 "3.  Check cloud status"         16 142 $kw { Start-Step "Checking cloud status" "cloud-status.bat" } | Out-Null
New-Key $c6 "4.  Download builds + installers" 16 182 $kw { Start-Step "Downloading cloud builds" "cloud-download.bat" } | Out-Null
$y += 230 + 10

# ---- licensing (Base44) - shared with every OCR Audio plug-in
. (Join-Path $Tools "LicenseSetup.ps1")
$c7 = New-Card $left "Licensing  (Base44)" $cx $y $cw 130
$licStatus = New-Text $c7 "" 16 38 $kw 20 $cDim $fLabel
$licMatch  = New-Text $c7 "" 16 58 $kw 20 $cDim $fSmall
function Update-LicStatus {
    $hs = Get-HeaderState
    if ($hs -match '^[0-9a-fA-F]+$') {
        $licStatus.Text = "ON - key " + (Get-HeaderFingerprint $script:HeaderFile) + " - trial + OCRA keys"; $licStatus.ForeColor = $cGood
    } else {
        $licStatus.Text = "OFF - builds are DEVELOPER BUILDS"; $licStatus.ForeColor = $cBad
    }
    $m = Get-CompManMatch
    switch ($m.state) {
        "same"        { $licMatch.Text = "Same key as CompMan - one license for all"; $licMatch.ForeColor = $cGood }
        "different"   { $licMatch.Text = "DIFFERENT key than CompMan ($($m.theirs))";  $licMatch.ForeColor = $cBad }
        "compman-off" { $licMatch.Text = "CompMan's licensing isn't applied yet";       $licMatch.ForeColor = $cDim }
        default       { $licMatch.Text = "CompMan not linked - LICENSE SETUP > IMPORT";  $licMatch.ForeColor = $cDim }
    }
}
New-Key $c7 "LICENSE SETUP  (keys, Base44, test)" 16 84 $kw { Show-LicenseSetup; Update-LicStatus } "primary" 34 "Import CompMan's settings and APPLY: one key unlocks every OCR plug-in" | Out-Null
$y += 130 + 10

$help = New-Text $left "DEV builds never expire. RELEASE builds use the OCR Audio license - one key unlocks every OCR plug-in. Every installer asks for the key, or the customer can skip and activate later inside any plug-in." $cx $y $cw 64 $cDim $fSmall
$y += 74
# bottom spacer so the last card can scroll fully into view
$spacer = New-Object System.Windows.Forms.Panel
$spacer.Location = New-Object System.Drawing.Point(0, $y)
$spacer.Size = New-Object System.Drawing.Size(1, 8)
$left.Controls.Add($spacer)

# =====================================================================================================
Update-GitHubStatus
Update-LicStatus
Write-Log "Welcome to the OCR Pedalboard Builder.`r`n"
Write-Log "Project folder: $Root`r`n`r`n"
Write-Log "1. Tick plug-ins in the middle column (category names tick a whole group).`r`n"
Write-Log "2. Build DEV / RELEASE: always ONE plug-in at a time at low priority. Pick the cores under CPU WHILE BUILDING.`r`n"
Write-Log "3. Installers: 'Single installers' (one per ticked plug-in) or 'MASTER BUNDLE installer' (every built plug-in + license page).`r`n"
Write-Log "   One click: 'Release ticked plug-ins' or 'Release FULL BUNDLE (all 61)'.  STOP keeps what's finished.`r`n"
Write-Log "Zero CPU on your laptop: the CLOUD buttons build the Mac installers (Universal, Apple Silicon, Intel) on GitHub.`r`n`r`n"
if ((Get-HeaderState) -notmatch '^[0-9a-fA-F]+$') {
    Write-Log "LICENSING IS OFF: every build is unlocked. Click LICENSE SETUP, then IMPORT SETTINGS FROM COMPMAN + APPLY,`r`n"
    Write-Log "so these plug-ins use the same OCR Audio key as CompMan and your other OCR plug-ins.`r`n`r`n"
}
if ($Root -match '[()]') {
    Write-Log "Note: the project folder name contains brackets. That's fine now, but a simple path like C:\Dev\OCR-Pedalboard is safest.`r`n`r`n"
}

$form.Add_Shown({
    Set-DarkTitleBar $form
    Set-DarkScrollbars $log
    Set-DarkScrollbars $left
    Set-DarkScrollbars $rows
    Layout-Log
    Layout-Mid
    $activity.Location = New-Object System.Drawing.Point(($statusBar.Width - 236), 11)
    $form.Refresh()
})
$form.Add_FormClosing({ $timer.Stop(); $connectTimer.Stop(); $anim.Stop() })
[void]$form.ShowDialog()
