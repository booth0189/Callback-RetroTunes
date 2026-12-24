# Toetsenbord van de Commodore Callback 8020 als venster op de pc.
# Indeling volgens de technische tekening op commodore.net/callback:
#   softkey - navigatiekruis met OK - softkey / bellen - ophangen / F1 - C= - F3 / 1-9 / * 0 #
# Elke knop stuurt de bijbehorende toets naar de Sailfish-emulator in VirtualBox.
# Indrukken en loslaten worden apart gestuurd, dus "OK lang ingedrukt" werkt ook.
# Starten: dubbelklik op 8020-toetsenbord.cmd (in dezelfde map).

param([string]$Vm = "SailfishOS-5.1.0.11")

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$vbox = Join-Path $env:ProgramFiles "Oracle\VirtualBox\VBoxManage.exe"
if (-not (Test-Path $vbox)) {
    [System.Windows.Forms.MessageBox]::Show("VBoxManage.exe niet gevonden: $vbox", "8020-toetsenbord") | Out-Null
    exit 1
}

# Scancodes (PC/AT set 1). 'down' = indrukken, 'up' = loslaten.
$keys = @{
    "up"    = @{ down = "e0 48"; up = "e0 c8" }
    "down"  = @{ down = "e0 50"; up = "e0 d0" }
    "left"  = @{ down = "e0 4b"; up = "e0 cb" }
    "right" = @{ down = "e0 4d"; up = "e0 cd" }
    "ok"    = @{ down = "1c";    up = "9c" }
    "back"  = @{ down = "01";    up = "81" }      # Esc  = Terug
    "c"     = @{ down = "0e";    up = "8e" }      # Backspace = C / wissen
    "menu"  = @{ down = "3b";    up = "bb" }      # F1 = Menu / opties
    "f2"    = @{ down = "3c";    up = "bc" }      # F2 = naar Nu speelt
    "f3"    = @{ down = "3d";    up = "bd" }      # F3
    "softl" = @{ down = "e0 5d"; up = "e0 dd" }   # Menu-toets
    "call"  = @{ down = "06";    up = "86" }      # zelfde als 5 = afspelen / pauze
    "1" = @{ down = "02"; up = "82" }; "2" = @{ down = "03"; up = "83" }; "3" = @{ down = "04"; up = "84" }
    "4" = @{ down = "05"; up = "85" }; "5" = @{ down = "06"; up = "86" }; "6" = @{ down = "07"; up = "87" }
    "7" = @{ down = "08"; up = "88" }; "8" = @{ down = "09"; up = "89" }; "9" = @{ down = "0a"; up = "8a" }
    "0" = @{ down = "0b"; up = "8b" }
    "star" = @{ down = "37";       up = "b7" }        # * (numeriek toetsenblok)
    "hash" = @{ down = "2a 04";    up = "84 aa" }     # Shift+3 = #
}

function Send-Code([string]$codes) {
    # Synchroon, zodat indrukken en loslaten in de goede volgorde aankomen
    $vbArgs = @("controlvm", $Vm, "keyboardputscancode") + ($codes -split " ")
    & $vbox @vbArgs 2>$null | Out-Null
}


# Kleuren zoals de groenblauwe 8020 op de productfoto
$bodyColor   = [System.Drawing.Color]::FromArgb(95, 150, 152)
$keyColor    = [System.Drawing.Color]::FromArgb(125, 178, 179)
$navColor    = [System.Drawing.Color]::FromArgb(110, 165, 166)
$keyPressed  = [System.Drawing.Color]::FromArgb(242, 193, 78)
$textColor   = [System.Drawing.Color]::FromArgb(22, 46, 48)
$subColor    = [System.Drawing.Color]::FromArgb(40, 75, 77)
$green       = [System.Drawing.Color]::FromArgb(30, 110, 60)
$red         = [System.Drawing.Color]::FromArgb(170, 40, 40)

$form = New-Object System.Windows.Forms.Form
$form.Text = "Callback 8020 - toetsenbord"
$form.ClientSize = New-Object System.Drawing.Size(300, 470)
$form.FormBorderStyle = "FixedToolWindow"
$form.TopMost = $true
$form.BackColor = $bodyColor
$form.StartPosition = "Manual"
$form.Location = New-Object System.Drawing.Point(40, 120)

$tip = New-Object System.Windows.Forms.ToolTip

function New-Key([string]$name, [string]$label, [int]$x, [int]$y, [int]$w, [int]$h,
                 [string]$sub = "", $color = $keyColor, [int]$fontSize = 13, $fore = $textColor, [string]$help = "") {
    $b = New-Object System.Windows.Forms.Label
    $b.Text = if ($sub) { "$label`n$sub" } else { $label }
    $b.TextAlign = "MiddleCenter"
    $b.Location = New-Object System.Drawing.Point($x, $y)
    $b.Size = New-Object System.Drawing.Size($w, $h)
    $b.BackColor = $color
    $b.ForeColor = $fore
    $b.BorderStyle = "FixedSingle"
    $b.Font = New-Object System.Drawing.Font("Segoe UI", $fontSize, [System.Drawing.FontStyle]::Bold)
    $b.Tag = @{ name = $name; color = $color }
    $b.Cursor = [System.Windows.Forms.Cursors]::Hand
    if ($help) { $tip.SetToolTip($b, $help) }
    $b.Add_MouseDown({
        param($s, $e)
        $s.BackColor = $keyPressed
        Send-Code $keys[$s.Tag.name].down
    })
    $b.Add_MouseUp({
        param($s, $e)
        $s.BackColor = $s.Tag.color
        Send-Code $keys[$s.Tag.name].up
    })
    $form.Controls.Add($b)
}

$logo = New-Object System.Windows.Forms.Label
$logo.Text = "callback 8020"
$logo.ForeColor = $textColor
$logo.Font = New-Object System.Drawing.Font("Segoe UI", 11, [System.Drawing.FontStyle]::Bold)
$logo.TextAlign = "MiddleCenter"
$logo.Location = New-Object System.Drawing.Point(0, 4)
$logo.Size = New-Object System.Drawing.Size(300, 22)
$form.Controls.Add($logo)

# Rij 1: softkeys links/rechts, navigatiekruis in het midden
New-Key "softl" "—" 14 34 72 28 "" $keyColor 12 $textColor "Linker softkey: menu / opties"
New-Key "back"  "—" 214 34 72 28 "" $keyColor 12 $textColor "Rechter softkey: terug"
New-Key "up"    "▲"  118 30  64 30 "" $navColor 11 $textColor "Omhoog"
New-Key "left"  "◀"  90  62  38 40 "" $navColor 11 $textColor "Links / terug / vorig nummer"
New-Key "ok"    "OK" 130 62  40 40 "" $navColor 10 $textColor "OK (lang = opties)"
New-Key "right" "▶"  172 62  38 40 "" $navColor 11 $textColor "Rechts / openen / volgend nummer"
New-Key "down"  "▼"  118 104 64 30 "" $navColor 11 $textColor "Omlaag"

# Rij 2: bellen en ophangen
New-Key "call" "✆" 14 70 72 34 "" $keyColor 16 $green "Groene toets: afspelen / pauze"
New-Key "back" "✆" 214 70 72 34 "" $keyColor 16 $red "Rode toets: terug"

# Rij 3: F1, Commodore-toets, F3
New-Key "menu" "F1" 14 144 84 40 "" $keyColor 12 $textColor "F1: opties"
New-Key "f2"   "C=" 108 144 84 40 "" $keyColor 14 $textColor "C=-toets: naar Nu speelt"
New-Key "f3"   "F3" 202 144 84 40 "" $keyColor 12 $textColor "F3"

# T9-toetsen; onder de letters wat de toets in RetroTunes doet
$grid = @(
    @("1", "1", "",     "-10s"),   @("2", "2", "abc", "omhoog"),  @("3", "3", "def",  "+10s"),
    @("4", "4", "ghi",  "vorige"), @("5", "5", "jkl", "▶/II"),    @("6", "6", "mno",  "volgende"),
    @("7", "7", "pqrs", "pag ▲"),  @("8", "8", "tuv", "omlaag"),  @("9", "9", "wxyz", "pag ▼"),
    @("star", "*", "",  "shuffle"),@("0", "0", "+",   "nu speelt"), @("hash", "#", "", "herhalen")
)
for ($i = 0; $i -lt $grid.Count; $i++) {
    $col = $i % 3; $row = [math]::Floor($i / 3)
    $x = 14 + $col * 94; $y = 194 + $row * 64
    $label = if ($grid[$i][2]) { $grid[$i][1] + " " + $grid[$i][2] } else { $grid[$i][1] }
    New-Key $grid[$i][0] $label $x $y 84 56 $grid[$i][3] $keyColor 10 $textColor
}

$hint = New-Object System.Windows.Forms.Label
$hint.Text = "OK ingedrukt houden = opties"
$hint.ForeColor = $subColor
$hint.Font = New-Object System.Drawing.Font("Segoe UI", 8)
$hint.TextAlign = "MiddleCenter"
$hint.Location = New-Object System.Drawing.Point(0, 450)
$hint.Size = New-Object System.Drawing.Size(300, 18)
$form.Controls.Add($hint)

[void]$form.ShowDialog()
