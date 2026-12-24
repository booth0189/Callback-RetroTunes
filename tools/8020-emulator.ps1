# Commodore Callback 8020 als één opengeklapte telefoon op de pc.
# Het scherm van de Sailfish-emulator (VirtualBox) wordt in de bovenste helft ingebouwd
# en is aanraakbaar met de muis. De toetsen onderaan sturen de bijbehorende toets naar
# de emulator (indrukken en loslaten apart, dus "OK lang ingedrukt" werkt).
# Het plaatje (8020-voorkant.png) is uitgeknipt uit de technische tekening op commodore.net/callback.
# Starten: dubbelklik op 8020-emulator.cmd (in dezelfde map).

param([string]$Vm = "SailfishOS-5.1.0.11")

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$source = @'
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

public class PhoneKey {
    public string Name;      // sleutel in de scancode-tabel
    public string Label;     // tekst op de toets
    public string Sub;       // kleine tekst (letters)
    public string Help;      // functie in RetroTunes (tooltip)
    public RectangleF Rect;  // in ontwerp-coördinaten
    public bool Round;       // rond (navigatiekruis) of afgerond rechthoekig
    public Color Fore;
    public string Shape = "key"; // key, bar, ring
}

public class Phone8020 : Form {
    [DllImport("user32.dll")] static extern IntPtr SetParent(IntPtr child, IntPtr parent);
    [DllImport("user32.dll")] static extern int GetWindowLong(IntPtr h, int idx);
    [DllImport("user32.dll")] static extern int SetWindowLong(IntPtr h, int idx, int val);
    [DllImport("user32.dll")] static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool repaint);
    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern int GetWindowText(IntPtr h, StringBuilder sb, int max);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);

    const int GWL_STYLE = -16;
    const int WS_CHILD = 0x40000000, WS_POPUP = unchecked((int)0x80000000), WS_CAPTION = 0x00C00000,
              WS_THICKFRAME = 0x00040000, WS_SYSMENU = 0x00080000, WS_MINIMIZEBOX = 0x00020000,
              WS_MAXIMIZEBOX = 0x00010000, WS_VISIBLE = 0x10000000;

    // Maten in pixels van het plaatje 8020-voorkant.png (uit de technische tekening van Commodore).
    const float DW = 333f, DH = 1142f;
    static readonly RectangleF ScreenRect = new RectangleF(40, 159, 242, 337);
    // Omtrek van de telefoon op het plaatje en de echte maten (commodore.net):
    // open 228 x 61 mm, scherm 3,25" (4:3) = 49,5 x 66,0 mm.
    static readonly RectangleF PhoneOnImage = RectangleF.FromLTRB(4, 52, 317, 1134);
    const float PhoneW_mm = 61f, PhoneH_mm = 228f, ScreenW_mm = 49.53f, ScreenH_mm = 66.04f;
    const float EdgeMargin = 12f;
    float sx = 1f, sy = 1f, ox = 0f, oy = 0f;   // plaatje -> venster
    float pxPerMm = 3.78f;
    Image skin;

    readonly string vboxManage;
    readonly string vm;
    float scale = 1f;
    IntPtr vmWindow = IntPtr.Zero;
    int vmOldStyle;
    IntPtr vmOldParent = IntPtr.Zero;
    readonly Panel screenHost = new Panel();
    readonly List<PhoneKey> keys = new List<PhoneKey>();
    readonly Dictionary<string, string[]> codes = new Dictionary<string, string[]>();
    PhoneKey pressed;
    readonly ToolTip tip = new ToolTip();
    PhoneKey hovered;
    readonly Timer attachTimer = new Timer();
    string status = "Emulator zoeken...";

    static readonly Color Body = Color.FromArgb(96, 152, 154);
    static readonly Color BodyDark = Color.FromArgb(58, 104, 106);
    static readonly Color BodyLight = Color.FromArgb(132, 186, 187);
    static readonly Color KeyFace = Color.FromArgb(120, 175, 176);
    static readonly Color KeyEdge = Color.FromArgb(40, 78, 80);
    static readonly Color KeyText = Color.FromArgb(18, 40, 42);
    static readonly Color KeyLit = Color.FromArgb(242, 193, 78);

    public Phone8020(string vboxManage, string vm, string skinPath, double pxPerMmArg) {
        if (pxPerMmArg > 1) pxPerMm = (float)pxPerMmArg;
        skin = Image.FromFile(skinPath);
        this.vboxManage = vboxManage;
        this.vm = vm;
        Text = "Commodore Callback 8020 - emulator";
        FormBorderStyle = FormBorderStyle.FixedSingle;
        MaximizeBox = false;
        BackColor = Color.FromArgb(238, 232, 216);
        DoubleBuffered = true;
        StartPosition = FormStartPosition.Manual;

        Rectangle wa = Screen.PrimaryScreen.WorkingArea;
        int chrome = SystemInformation.CaptionHeight + 2 * SystemInformation.FixedFrameBorderSize.Height + 8;
        // Ware grootte: de telefoon wordt 61 x 228 mm op dit beeldscherm
        // Eén schaal voor breedte en hoogte (niets uitrekken), zo gekozen dat het display
        // van de tekening precies de echte breedte van 49,5 mm krijgt. Het 4:3-beeld van de
        // emulator past dan in het display van de tekening (die is iets hoger dan 4:3);
        // de telefoon zelf komt daarmee op ca. 64 x 221 mm.
        sx = ScreenW_mm * pxPerMm / ScreenRect.Width;
        sy = sx;
        float maxH = wa.Height - chrome - 2 * EdgeMargin;
        if (PhoneOnImage.Height * sy > maxH) { float f = maxH / (PhoneOnImage.Height * sy); sx *= f; sy *= f; pxPerMm *= f; }
        ox = EdgeMargin - PhoneOnImage.X * sx;
        oy = EdgeMargin - PhoneOnImage.Y * sy;
        scale = sy;
        ClientSize = new Size((int)Math.Round(PhoneOnImage.Width * sx + 2 * EdgeMargin),
                              (int)Math.Round(PhoneOnImage.Height * sy + 2 * EdgeMargin));
        Location = new Point(wa.Left + 20, wa.Top + 4);

        screenHost.BackColor = Color.Black;
        Controls.Add(screenHost);
        LayoutScreen();

        DefineCodes();
        DefineKeys();

        // Ook het pc-toetsenbord doorgeven als het telefoonvenster de focus heeft
        KeyPreview = true;
        KeyDown += OnKeyDown;
        KeyUp += OnKeyUp;
        MouseDown += OnDown;
        MouseUp += OnUp;
        MouseMove += OnMove;
        FormClosing += delegate { Detach(); };

        attachTimer.Interval = 1000;
        attachTimer.Tick += delegate { TryAttach(); };
        attachTimer.Start();
        Shown += delegate { TryAttach(); };
    }

    void LayoutScreen() {
        // Echt formaat van het display, in het midden van het scherm op het plaatje
        float cx = ox + (ScreenRect.X + ScreenRect.Width / 2) * sx;
        float cy = oy + (ScreenRect.Y + ScreenRect.Height / 2) * sy;
        float w = ScreenW_mm * pxPerMm, h = ScreenH_mm * pxPerMm;
        screenHost.Bounds = Rectangle.Round(new RectangleF(cx - w / 2, cy - h / 2, w, h));
        if (vmWindow != IntPtr.Zero)
            MoveWindow(vmWindow, 0, 0, screenHost.Width, screenHost.Height, true);
    }

    // ------------------------------------------------------------ emulatorvenster

    IntPtr FindVmWindow() {
        IntPtr found = IntPtr.Zero;
        foreach (Process p in Process.GetProcessesByName("VirtualBoxVM")) {
            int pid = p.Id;
            EnumWindows(delegate(IntPtr h, IntPtr l) {
                uint wpid;
                GetWindowThreadProcessId(h, out wpid);
                if (wpid != pid || !IsWindowVisible(h)) return true;
                StringBuilder sb = new StringBuilder(256);
                GetWindowText(h, sb, 256);
                if (sb.ToString().StartsWith(vm)) { found = h; return false; }
                return true;
            }, IntPtr.Zero);
            if (found != IntPtr.Zero) break;
        }
        return found;
    }
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);

    void TryAttach() {
        if (vmWindow != IntPtr.Zero && IsWindow(vmWindow)) return;
        vmWindow = IntPtr.Zero;
        IntPtr h = FindVmWindow();
        if (h == IntPtr.Zero) {
            status = "Emulator niet gevonden - start hem via de SDK";
            Invalidate();
            return;
        }
        vmOldStyle = GetWindowLong(h, GWL_STYLE);
        // Eerst als los venster zonder rand op de juiste maat zetten, zodat VirtualBox
        // zijn scherm opnieuw schaalt; daarna pas in de telefoon hangen.
        int bare = vmOldStyle & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
        SetWindowLong(h, GWL_STYLE, bare);
        Point at = screenHost.PointToScreen(Point.Empty);
        MoveWindow(h, at.X, at.Y, screenHost.Width, screenHost.Height, true);
        for (int i = 0; i < 8; i++) { Application.DoEvents(); System.Threading.Thread.Sleep(100); }
        int style = (bare & ~WS_POPUP) | WS_CHILD | WS_VISIBLE;
        SetWindowLong(h, GWL_STYLE, style);
        vmOldParent = SetParent(h, screenHost.Handle);
        vmWindow = h;
        MoveWindow(h, 0, 0, screenHost.Width, screenHost.Height, true);
        ShowWindow(h, 5);
        status = "";
        Invalidate();
    }

    void Detach() {
        attachTimer.Stop();
        if (vmWindow == IntPtr.Zero || !IsWindow(vmWindow)) return;
        SetParent(vmWindow, IntPtr.Zero);
        SetWindowLong(vmWindow, GWL_STYLE, vmOldStyle);
        MoveWindow(vmWindow, Right + 10, Top, 500, 700, true);
        ShowWindow(vmWindow, 5);
        vmWindow = IntPtr.Zero;
    }

    // ------------------------------------------------------------ toetsen

    void Code(string name, string down, string up) { codes[name] = new string[] { down, up }; }

    void DefineCodes() {
        Code("up", "e0 48", "e0 c8"); Code("down", "e0 50", "e0 d0");
        Code("left", "e0 4b", "e0 cb"); Code("right", "e0 4d", "e0 cd");
        Code("ok", "1c", "9c");
        Code("softl", "e0 5d", "e0 dd");  // Menu
        Code("softr", "01", "81");        // Esc = terug
        Code("call", "06", "86");         // 5 = afspelen / pauze
        Code("end", "01", "81");          // Esc = terug
        Code("f1", "3b", "bb"); Code("cbm", "3c", "bc"); Code("f3", "3d", "bd");
        Code("1", "02", "82"); Code("2", "03", "83"); Code("3", "04", "84");
        Code("4", "05", "85"); Code("5", "06", "86"); Code("6", "07", "87");
        Code("7", "08", "88"); Code("8", "09", "89"); Code("9", "0a", "8a");
        Code("0", "0b", "8b");
        Code("star", "37", "b7");
        Code("hash", "2a 04", "84 aa");
    }

    PhoneKey Add(string name, string label, string sub, string help, float x, float y, float w, float h) {
        PhoneKey k = new PhoneKey();
        k.Name = name; k.Label = label; k.Sub = sub; k.Help = help;
        k.Rect = new RectangleF(x, y, w, h); k.Fore = KeyText;
        keys.Add(k);
        return k;
    }

    PhoneKey Box(string name, string help, float x1, float y1, float x2, float y2) {
        return Add(name, "", "", help, x1, y1, x2 - x1, y2 - y1);
    }

    void DefineKeys() {
        // Posities van de toetsen op het plaatje
        Box("softl", "Linker softkey: opties", 38, 688, 103, 730);
        Box("softr", "Rechter softkey: terug", 218, 688, 283, 730);
        Box("call", "Groene toets: afspelen / pauze", 38, 742, 103, 790);
        Box("end", "Rode toets: terug", 218, 742, 283, 790);
        Box("up", "Omhoog", 138, 682, 184, 720);
        Box("down", "Omlaag", 138, 752, 184, 792);
        Box("left", "Links / terug / vorig nummer", 108, 715, 143, 760);
        Box("right", "Rechts / openen / volgend nummer", 178, 715, 214, 760);
        Box("ok", "OK (ingedrukt houden = opties)", 143, 720, 178, 752).Round = true;
        Box("f1", "F1: opties", 33, 803, 106, 845);
        Box("cbm", "Commodore-toets: naar Nu speelt", 123, 803, 200, 845);
        Box("f3", "F3", 213, 803, 288, 845);
        string[] names = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "star", "0", "hash" };
        string[] helps = { "1: 10 s terug", "2: omhoog", "3: 10 s vooruit", "4: vorig nummer", "5: afspelen / pauze",
                           "6: volgend nummer", "7: pagina omhoog", "8: omlaag", "9: pagina omlaag", "*: shuffle",
                           "0: naar Nu speelt", "#: herhalen" };
        float[] xs = { 38, 125, 213 };
        float[] ws = { 70, 75, 73 };
        float[] ys = { 860, 920, 980, 1035 };
        for (int i = 0; i < 12; i++) {
            int col = i % 3, row = i / 3;
            Add(names[i], "", "", helps[i], xs[col], ys[row], ws[col], 45);
        }
    }

    PointF ToDesign(Point p) { return new PointF((p.X - ox) / sx, (p.Y - oy) / sy); }

    PhoneKey HitTest(Point p) {
        PointF d = ToDesign(p);
        // OK eerst (ligt midden in het kruis)
        for (int i = keys.Count - 1; i >= 0; i--)
            if (keys[i].Rect.Contains(d)) return keys[i];
        return null;
    }

    void Send(string codeString) {
        try {
            ProcessStartInfo psi = new ProcessStartInfo(vboxManage,
                "controlvm \"" + vm + "\" keyboardputscancode " + codeString);
            psi.CreateNoWindow = true;
            psi.UseShellExecute = false;
            Process p = Process.Start(psi);
            p.WaitForExit(2000);
        } catch (Exception) { }
    }

    void OnDown(object s, MouseEventArgs e) {
        PhoneKey k = HitTest(e.Location);
        if (k == null || !codes.ContainsKey(k.Name)) return;
        pressed = k;
        Invalidate();
        Update();
        Send(codes[k.Name][0]);
    }

    void OnUp(object s, MouseEventArgs e) {
        if (pressed == null) return;
        PhoneKey k = pressed;
        pressed = null;
        Invalidate();
        Send(codes[k.Name][1]);
    }

    string KeyName(KeyEventArgs e) {
        switch (e.KeyCode) {
            case Keys.Up: return "up";
            case Keys.Down: return "down";
            case Keys.Left: return "left";
            case Keys.Right: return "right";
            case Keys.Enter: return "ok";
            case Keys.Escape: return "end";
            case Keys.Back: return "end";
            case Keys.F1: return "f1";
            case Keys.F2: return "cbm";
            case Keys.F3: return "f3";
            case Keys.Apps: return "softl";
            case Keys.Multiply: return "star";
            case Keys.D3: if (e.Shift) return "hash"; return "3";
            case Keys.D8: if (e.Shift) return "star"; return "8";
        }
        if (e.KeyCode >= Keys.D0 && e.KeyCode <= Keys.D9) return ((int)(e.KeyCode - Keys.D0)).ToString();
        if (e.KeyCode >= Keys.NumPad0 && e.KeyCode <= Keys.NumPad9) return ((int)(e.KeyCode - Keys.NumPad0)).ToString();
        return null;
    }

    readonly HashSet<string> keysDown = new HashSet<string>();

    void OnKeyDown(object s, KeyEventArgs e) {
        string n = KeyName(e);
        if (n == null || !codes.ContainsKey(n)) return;
        e.Handled = true; e.SuppressKeyPress = true;
        if (keysDown.Contains(n)) return;   // ingedrukt houden herhaalt niet
        keysDown.Add(n);
        // Indrukken en loslaten in één keer, anders ziet de emulator een
        // ingedrukt gehouden toets en gaat hij herhalen.
        Send(codes[n][0] + " " + codes[n][1]);
    }

    void OnKeyUp(object s, KeyEventArgs e) {
        string n = KeyName(e);
        if (n == null) return;
        e.Handled = true;
        keysDown.Remove(n);
    }

    // Pijltjes worden anders door Windows Forms gebruikt om tussen onderdelen te springen
    protected override bool ProcessCmdKey(ref Message msg, Keys keyData) {
        Keys k = keyData & Keys.KeyCode;
        if (k == Keys.Up || k == Keys.Down || k == Keys.Left || k == Keys.Right) {
            bool repeat = (msg.LParam.ToInt64() & 0x40000000) != 0;
            string n = KeyName(new KeyEventArgs(keyData));
            if (!repeat && n != null) Send(codes[n][0] + " " + codes[n][1]);
            return true;
        }
        return base.ProcessCmdKey(ref msg, keyData);
    }

    void OnMove(object s, MouseEventArgs e) {
        PhoneKey k = HitTest(e.Location);
        Cursor = k != null ? Cursors.Hand : Cursors.Default;
        if (k != hovered) {
            hovered = k;
            tip.SetToolTip(this, k != null ? k.Help : "");
        }
    }

    // ------------------------------------------------------------ tekenen

    static GraphicsPath RoundRect(RectangleF r, float rad) {
        GraphicsPath p = new GraphicsPath();
        float d = Math.Min(rad * 2, Math.Min(r.Width, r.Height));
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
        p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure();
        return p;
    }

    protected override void OnPaint(PaintEventArgs e) {
        Graphics g = e.Graphics;
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.TranslateTransform(ox, oy);
        g.ScaleTransform(sx, sy);
        g.DrawImage(skin, new RectangleF(0, 0, DW, DH));
        // Het voorbeeldscherm van het plaatje afdekken; het echte display (op ware grootte)
        // komt erin, de rest is de zwarte rand rond het display.
        // Zelfde grijs als het glas rond het display, zodat er geen zwarte randjes zijn
        using (SolidBrush glass = new SolidBrush(Color.FromArgb(174, 174, 173))) g.FillRectangle(glass, ScreenRect);
        if (pressed != null) {
            using (SolidBrush b = new SolidBrush(Color.FromArgb(110, 242, 193, 78))) {
                if (pressed.Round) g.FillEllipse(b, pressed.Rect);
                else using (GraphicsPath p = RoundRect(pressed.Rect, 10)) g.FillPath(b, p);
            }
        }
        if (status != "") {
            using (SolidBrush bg = new SolidBrush(Color.FromArgb(60, 60, 60))) g.FillRectangle(bg, ScreenRect);
            using (Font f = new Font("Segoe UI", 10f))
                g.DrawString(status, f, Brushes.White, ScreenRect,
                             new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center });
        }
    }
}
'@

Add-Type -TypeDefinition $source -ReferencedAssemblies System.Windows.Forms, System.Drawing

$vbox = Join-Path $env:ProgramFiles "Oracle\VirtualBox\VBoxManage.exe"
if (-not (Test-Path $vbox)) {
    [System.Windows.Forms.MessageBox]::Show("VBoxManage.exe niet gevonden: $vbox", "8020-emulator") | Out-Null
    exit 1
}

# Schaalbare weergave aanzetten, zodat het emulatorscherm in de telefoon past
& $vbox setextradata $Vm GUI/Scale true 2>$null | Out-Null
& $vbox setextradata $Vm GUI/ShowMiniToolBar false 2>$null | Out-Null

# Emulator starten als hij nog niet draait
$state = (& $vbox showvminfo $Vm --machinereadable 2>$null | Select-String '^VMState=') -replace '.*="?([^"]*)"?', '$1'
if ($state -ne "running") {
    $sfdk = "C:\SailfishOS\bin\sfdk.exe"
    if (Test-Path $sfdk) { Start-Process -FilePath $sfdk -ArgumentList "emulator", "start", $Vm -WindowStyle Hidden }
}

[System.Windows.Forms.Application]::EnableVisualStyles()
$skin = Join-Path $PSScriptRoot "8020-voorkant.png"
# Echte pixels per millimeter van het beeldscherm (uit de EDID-gegevens van de monitor)
$pxPerMm = 0
try {
    $mon = Get-CimInstance -Namespace root\wmi -ClassName WmiMonitorBasicDisplayParams -ErrorAction Stop | Where-Object { $_.Active } | Select-Object -First 1
    $scr = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    if ($mon -and $mon.MaxHorizontalImageSize -gt 0) {
        # EDID geeft hele centimeters; voor 16:9 rekenen we via de diagonaal voor meer precisie
        $wcm = [double]$mon.MaxHorizontalImageSize; $hcm = [double]$mon.MaxVerticalImageSize
        $diagIn = [math]::Round([math]::Sqrt($wcm * $wcm + $hcm * $hcm) / 2.54)
        $ratio = $scr.Width / $scr.Height
        $wmm = $diagIn * 25.4 * $ratio / [math]::Sqrt($ratio * $ratio + 1)
        $pxPerMm = $scr.Width / $wmm
    }
} catch { }
[System.Windows.Forms.Application]::Run((New-Object Phone8020 -ArgumentList $vbox, $Vm, $skin, $pxPerMm))
