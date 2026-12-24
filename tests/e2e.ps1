# Drives the installed snip with the real hotkey and mouse over a full-screen test pattern.
# It takes over the mouse and keyboard for about a minute, so it refuses to start over a full-screen program
# or while someone is using the computer. Clipboard and settings are put back at the end.
param([string]$Shots = (Join-Path $env:TEMP 'snip-e2e'))
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -ReferencedAssemblies System.Drawing.Common, System.Drawing.Primitives, System.Windows.Forms, System.Windows.Forms.Primitives, System.ComponentModel.Primitives, System.Private.Windows.GdiPlus, System.Threading.Thread -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

public static class Ui {
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr c);
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] static extern void mouse_event(uint flags, int x, int y, uint data, UIntPtr extra);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern bool GetCursorPos(out Point p);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr w, StringBuilder s, int n);

    public static void Aware() { SetProcessDpiAwarenessContext(new IntPtr(-4)); }
    public static void Pump(int ms) {
        var end = Environment.TickCount64 + ms;
        do { Application.DoEvents(); System.Threading.Thread.Sleep(5); } while (Environment.TickCount64 < end);
    }
    public static string Front() { var s = new StringBuilder(128); GetClassNameW(GetForegroundWindow(), s, 128); return s.ToString(); }
    public static bool WaitFront(string name, bool present) {
        for (int i = 0; i < 150; i++) { if ((Front() == name) == present) return true; Pump(10); }
        return false;
    }
    public static void Keys(params byte[] keys) {
        foreach (var k in keys) { keybd_event(k, 0, 0, UIntPtr.Zero); Pump(15); }
        for (int i = keys.Length - 1; i >= 0; i--) { keybd_event(keys[i], 0, 2, UIntPtr.Zero); Pump(15); }
    }
    static void Need() { if (Front() != "snip.selector") throw new Exception("the selector is not in front, no click was sent"); }
    [StructLayout(LayoutKind.Sequential)] struct Input { public uint size, time; }
    [StructLayout(LayoutKind.Sequential)] struct Box { public int l, t, r, b; }
    [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref Input i);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr w, out Box b);
    [DllImport("user32.dll")] static extern int GetSystemMetrics(int i);
    public static string WhyNotNow() {
        Box b; GetWindowRect(GetForegroundWindow(), out b);
        bool desktop = Front() == "Progman" || Front() == "WorkerW";
        if (!desktop && b.l <= 0 && b.t <= 0 && b.r >= GetSystemMetrics(0) && b.b >= GetSystemMetrics(1)) return "a full-screen program is in front";
        var i = new Input { size = 8 }; GetLastInputInfo(ref i);
        return unchecked((uint)Environment.TickCount - i.time) < 5000 ? "someone is using the computer" : null;
    }

    static Point wanted;
    static void Still() { Point p; GetCursorPos(out p); if (p != wanted) throw new Exception("someone else moved the mouse: wanted " + wanted + ", found " + p); }
    static void Put(int x, int y) { wanted = new Point(x, y); SetCursorPos(x, y); Pump(30); Still(); }
    public static void Down(int x, int y) { Put(x, y); Need(); mouse_event(2, 0, 0, 0, UIntPtr.Zero); Pump(30); Still(); }
    public static void MoveTo(int x, int y) { Put(x, y); }
    public static void Up() { mouse_event(4, 0, 0, 0, UIntPtr.Zero); Pump(30); Still(); }
    public static void Release() { mouse_event(4, 0, 0, 0, UIntPtr.Zero); }
    public static void RightClick(int x, int y) { SetCursorPos(x, y); Pump(30); Need(); mouse_event(8, 0, 0, 0, UIntPtr.Zero); mouse_event(16, 0, 0, 0, UIntPtr.Zero); Pump(30); }

    public static Bitmap Pattern(int w, int h) {
        var b = new Bitmap(w, h, PixelFormat.Format32bppRgb);
        var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppRgb);
        var row = new int[w];
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) row[x] = ((x * 7 + y) & 255) << 16 | ((y * 5 + x / 3) & 255) << 8 | ((x ^ y) & 255);
            Marshal.Copy(row, 0, d.Scan0 + y * d.Stride, w);
        }
        b.UnlockBits(d);
        return b;
    }
    static int[] Pixels(Bitmap b, Rectangle r) {
        var d = b.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        var all = new int[r.Width * r.Height];
        for (int y = 0; y < r.Height; y++) Marshal.Copy(d.Scan0 + y * d.Stride, all, y * r.Width, r.Width);
        b.UnlockBits(d);
        return all;
    }
    public static string Compare(Bitmap full, Rectangle r, Bitmap got) {
        if (got == null) return "no image";
        if (got.Width != r.Width || got.Height != r.Height) return "size " + got.Width + "x" + got.Height + ", expected " + r.Width + "x" + r.Height;
        var a = Pixels(full, r); var b = Pixels(got, new Rectangle(0, 0, r.Width, r.Height));
        int wrong = 0;
        for (int i = 0; i < a.Length; i++) if (((a[i] ^ b[i]) & 0xFFFFFF) != 0) wrong++;
        return wrong == 0 ? "ok" : wrong + " wrong pixels";
    }
}
'@

[Ui]::Aware()
$reason = [Ui]::WhyNotNow()
if ($reason) { "Not started: $reason."; exit 2 }
$script:failed = 0
$script:opening = @()
function Report([string]$what, [bool]$ok, [string]$detail = '') {
    if (-not $ok) { $script:failed++ }
    "{0}  {1}  {2}" -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what, $detail
}
function Start-Capture {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    [Ui]::Keys(0x11, 0x10, 0x31)
    if (-not [Ui]::WaitFront('snip.selector', $true)) { throw 'The hotkey did not open the selector.' }
    $script:opening += $clock.ElapsedMilliseconds
    [Ui]::Pump(60)
}
function Select-Area($x1, $y1, $x2, $y2) {
    Start-Capture
    [Ui]::Down($x1, $y1); [Ui]::MoveTo(($x1 + $x2) / 2, ($y1 + $y2) / 2); [Ui]::MoveTo($x2, $y2); [Ui]::Up()
    [void][Ui]::WaitFront('snip.selector', $false)
    [Ui]::Pump(350)
}
function Files { @(Get-ChildItem $folder -Filter *.png | Sort-Object CreationTime) }
function Save-Screen([string]$name) {
    $b = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height
    $g = [System.Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $g.Dispose()
    $b.Save((Join-Path $Shots $name)); $b.Dispose()
}
function Memory {
    $p = Get-Process -Id $snip.Id
    $private = (Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$($snip.Id)").WorkingSetPrivate
    "total {0:N1} MB, private in RAM {1:N1} MB, committed {2:N1} MB, handles {3}" -f ($p.WorkingSet64 / 1MB), ($private / 1MB), ($p.PrivateMemorySize64 / 1MB), $p.HandleCount
}
function Use-Folder([string]$path) {
    $lines = Get-Content $ini | Where-Object { $_ -notmatch '^folder=' }
    ($lines + "folder=$path") | Set-Content $ini -Encoding unicode
}

$snip = Get-Process snip
$ini = Join-Path $env:LOCALAPPDATA 'snip\snip.ini'
$iniBefore = [IO.File]::ReadAllBytes($ini)
$folder = Join-Path $Shots ('captures-ñandú-' + [guid]::NewGuid().ToString('N').Substring(0, 6))
New-Item -ItemType Directory -Force $folder | Out-Null
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$cursor = [System.Windows.Forms.Cursor]::Position

$clipText = if ([System.Windows.Forms.Clipboard]::ContainsText()) { [System.Windows.Forms.Clipboard]::GetText() }
$clipImage = if ([System.Windows.Forms.Clipboard]::ContainsImage()) { [System.Windows.Forms.Clipboard]::GetImage() }
$clipFiles = if ([System.Windows.Forms.Clipboard]::ContainsFileDropList()) { [System.Windows.Forms.Clipboard]::GetFileDropList() }

$pattern = [Ui]::Pattern($screen.Width, $screen.Height)
$form = New-Object System.Windows.Forms.Form
$form.FormBorderStyle = 'None'; $form.StartPosition = 'Manual'; $form.Bounds = $screen; $form.TopMost = $true
$form.BackgroundImageLayout = 'None'; $form.BackgroundImage = $pattern; $form.ShowInTaskbar = $false

try {
    "at rest, before: $(Memory)"
    $form.Show(); $form.Activate(); [Ui]::Pump(400)
    Use-Folder $folder

    $right = $screen.Width - 1; $bottom = $screen.Height - 1
    foreach ($case in @(
        @('down and right', 300, 200, 900, 650), @('up and left', 900, 650, 300, 200),
        @('down and left', 900, 200, 301, 651), @('up and right', 303, 650, 900, 203),
        @('whole screen', 0, 0, $right, $bottom), @('bottom right corner', ($right - 100), ($bottom - 70), $right, $bottom),
        @('one pixel tall', 500, 400, 800, 400))) {
        $count = (Files).Count
        Select-Area $case[1] $case[2] $case[3] $case[4]
        $x = [math]::Min($case[1], $case[3]); $y = [math]::Min($case[2], $case[4])
        $r = New-Object System.Drawing.Rectangle $x, $y, ([math]::Abs($case[3] - $case[1]) + 1), ([math]::Abs($case[4] - $case[2]) + 1)
        $clip = [System.Windows.Forms.Clipboard]::GetImage()
        $copied = [Ui]::Compare($pattern, $r, $clip)
        Report "copied: $($case[0])" ($copied -eq 'ok') $copied
        $new = Files
        $saved = if ($new.Count -eq $count + 1) { $b = New-Object System.Drawing.Bitmap $new[-1].FullName; [Ui]::Compare($pattern, $r, $b); $b.Dispose() } else { "$($new.Count - $count) files" }
        Report "saved:  $($case[0])" ($saved -eq 'ok') $saved
    }

    $count = (Files).Count
    Start-Capture; Save-Screen 'selector-start.png'
    [Ui]::Down(300, 200); [Ui]::MoveTo(1100, 700); Save-Screen 'selector-drag.png'
    [Ui]::Keys(0x1B)
    Report 'Esc cancels while dragging' ([Ui]::WaitFront('snip.selector', $false))
    [Ui]::Up()
    Start-Capture; [Ui]::Keys(0x1B)
    Report 'Esc cancels before dragging' ([Ui]::WaitFront('snip.selector', $false))
    Start-Capture; [Ui]::RightClick(600, 600)
    Report 'right click cancels' ([Ui]::WaitFront('snip.selector', $false))
    Start-Capture; [Ui]::Down(600, 600); [Ui]::MoveTo(601, 601); [Ui]::Up()
    Report 'a shaky click keeps waiting' ([Ui]::Front() -eq 'snip.selector')
    [Ui]::Keys(0x11, 0x10, 0x31); [Ui]::Pump(100)
    Report 'pressing the hotkey again changes nothing' ([Ui]::Front() -eq 'snip.selector')
    [Ui]::Keys(0x1B); [void][Ui]::WaitFront('snip.selector', $false); [Ui]::Pump(300)
    Report 'cancelling saves nothing' ((Files).Count -eq $count)

    Use-Folder (Join-Path $folder 'missing')
    Select-Area 100 100 400 300
    $clip = [System.Windows.Forms.Clipboard]::GetImage()
    $copied = [Ui]::Compare($pattern, (New-Object System.Drawing.Rectangle 100, 100, 301, 201), $clip)
    Report 'missing folder: still copied' ($copied -eq 'ok') $copied
    Report 'missing folder: not recreated' (-not (Test-Path (Join-Path $folder 'missing')))
    Use-Folder $folder

    $count = (Files).Count
    1..20 | ForEach-Object { Select-Area (50 + $_) 60 (1500 + $_) 900 }
    Report '20 captures in a row, 20 files' ((Files).Count -eq $count + 20) "$((Files).Count - $count)"
    "right after 20: $(Memory)"
    [Ui]::Pump(10000)
    "at rest, after: $(Memory)"
    Report 'no helper process left behind' (@(Get-Process snip).Count -eq 1)
    "from pressing the keys to the selector: {0:N0} ms on average, {1} at most" -f ($opening | Measure-Object -Average).Average, ($opening | Measure-Object -Maximum).Maximum
}
finally {
    [Ui]::Release()
    $form.Close()
    [IO.File]::WriteAllBytes($ini, $iniBefore)
    if ($clipFiles) { [System.Windows.Forms.Clipboard]::SetFileDropList($clipFiles) }
    elseif ($clipText) { [System.Windows.Forms.Clipboard]::SetText($clipText) }
    elseif ($clipImage) { [System.Windows.Forms.Clipboard]::SetImage($clipImage) }
    [System.Windows.Forms.Cursor]::Position = $cursor
}
"$script:failed failed. Screens and captures in $Shots"
exit [int]($script:failed -gt 0)
