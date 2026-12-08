# GUI test for lab 6. Needs a signed-in desktop. It kills running Server, Client1 and Client2
# processes, minimizes other windows and saves screenshots.
param(
    [string]$dir = "$PSScriptRoot\..\CppLab6\ARM64\Debug",
    [string]$shots = "$env:TEMP\lab6-shots"
)
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class N {
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumProc cb, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder b, int n);
  [DllImport("user32.dll")] public static extern int GetWindowLongW(IntPtr h, int i);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int ht, bool r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  public static IntPtr Edit(IntPtr parent, bool readOnly) {
    IntPtr found = IntPtr.Zero;
    EnumChildWindows(parent, (h, l) => {
      var c = new StringBuilder(32); GetClassNameW(h, c, 32);
      if (c.ToString() == "Edit" && ((GetWindowLongW(h, -16) & 0x800) != 0) == readOnly) { found = h; return false; }
      return true; }, IntPtr.Zero);
    return found;
  }
  public static string Text(IntPtr h) {
    int n = (int)SendMessageW(h, 0x000E, IntPtr.Zero, IntPtr.Zero);
    var b = new StringBuilder(n + 1); SendMessageW(h, 0x000D, (IntPtr)(n + 1), b); return b.ToString();
  }
}
'@
[N]::SetProcessDPIAware() | Out-Null
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
New-Item -ItemType Directory -Force $shots | Out-Null
$pass = 0; $fail = 0
function Check($name, $ok) { if ($ok) { $script:pass++; "PASS $name" } else { $script:fail++; "FAIL $name" } }
function Nap($ms = 600) { Start-Sleep -Milliseconds $ms }
function Run($exe, $class) {
  $null = Start-Process "$dir\$exe.exe" -PassThru
  for ($i = 0; $i -lt 100; $i++) { $h = [N]::FindWindowW($class, [NullString]::Value); if ($h -ne [IntPtr]::Zero) { return $h }; Nap 100 }
  throw "no window $class"
}
function Cmd($h, $id) { [N]::PostMessageW($h, 0x111, [IntPtr]$id, [IntPtr]::Zero) | Out-Null; Nap }
function Log($h) { [N]::Text([N]::Edit($h, $true)) }
function Count($h, $needle) { ([regex]::Matches((Log $h), [regex]::Escape($needle))).Count }
function Shot($name) {
  [System.Windows.Forms.Application]::DoEvents(); Nap 800
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
  $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen(0, 0, 0, 0, $bmp.Size)
  $bmp.Save("$shots\$name.png"); $g.Dispose(); $bmp.Dispose()
}
function Fresh {
  Get-Process Server, Client1, Client2 -ErrorAction SilentlyContinue | Stop-Process -Force; Nap
  $script:srv = Run Server Lab6Server; $script:c1 = Run Client1 Lab6Client1
  $script:c2 = Run Client2 Lab6Client2
  $w = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea.Width
  $cw = [int]($w * 0.38); $gap = [int](($w - 2 * $cw) / 3)
  [N]::MoveWindow($srv, [int]($w * 0.1), 10, [int]($w * 0.8), 470, $true) | Out-Null
  $x = $gap; foreach ($h in $c1, $c2) { [N]::MoveWindow($h, $x, 495, $cw, 340, $true) | Out-Null; $x += $cw + $gap }
  (New-Object -ComObject Shell.Application).MinimizeAll(); Nap
  if (-not $script:bg) {
    $script:bg = New-Object System.Windows.Forms.Form
    $bg.FormBorderStyle = 'None'; $bg.StartPosition = 'Manual'; $bg.ShowInTaskbar = $false
    $bg.Bounds = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
    $bg.BackColor = [System.Drawing.Color]::SteelBlue; $bg.TopMost = $true
    $bg.Show()
  }
  [System.Windows.Forms.Application]::DoEvents()
  foreach ($h in $c1, $c2, $srv) {
    [N]::ShowWindow($h, 9) | Out-Null
    [N]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x43) | Out-Null
    Nap 300
  }
}

Fresh
Cmd $c1 102
Check 'send without server is rejected' ((Log $c1) -match 'сервер не запущено')
Cmd $srv 102
Check 'server starts' ((Log $srv) -match 'Проєкцію створено')
Cmd $c1 102; Cmd $c2 102
Check 'auto read shows client 1' ((Log $srv) -match 'Клієнт 1 \|')
Check 'auto read shows client 2' ((Log $srv) -match 'Клієнт 2 \|')
"INFO " + (Log $srv)
Shot '1_auto'

Cmd $srv 105
$n1 = Count $srv '← Клієнт 1'; $n2 = Count $srv '← Клієнт 2'
Cmd $c2 102; Cmd $c1 102
Check 'manual mode does not read by itself' ((Count $srv '← Клієнт 1') -eq $n1 -and (Count $srv '← Клієнт 2') -eq $n2)
Cmd $srv 103
$l = Log $srv
Check 'read shows both in order' ($l.LastIndexOf('← Клієнт 2') -lt $l.LastIndexOf('← Клієнт 1') -and (Count $srv '← Клієнт 2') -eq ($n2 + 1))
Shot '3_manual'
$total = Count $srv '← '
Cmd $srv 103
Check 'second read finds nothing' ((Log $srv) -match 'Нових даних немає')
Check 'nothing duplicated' ((Count $srv '← ') -eq $total)

$n1 = Count $srv '← Клієнт 1'; $n2 = Count $srv '← Клієнт 2'
1..4 | % { Cmd $c1 102 }
Cmd $c2 102
Check '5th unread message is rejected' ((Log $c2) -match 'Усі комірки зайняті')
Shot '5_full'
Cmd $srv 103
Check 'all 4 slots read' ((Count $srv '← Клієнт 1') -eq ($n1 + 4))
Check 'rejected message not delivered' ((Count $srv '← Клієнт 2') -eq $n2)

$total = Count $srv '← '
Cmd $c1 102
Cmd $srv 105
Check 'enabling auto read picks up pending data' ((Count $srv '← ') -eq ($total + 1))

$p2 = Start-Process "$dir\Server.exe" -PassThru; Nap 1500
$second = [N]::FindWindowExW([IntPtr]::Zero, [IntPtr]::Zero, 'Lab6Server', [NullString]::Value)
if ($second -eq $srv) { $second = [N]::FindWindowExW([IntPtr]::Zero, $srv, 'Lab6Server', [NullString]::Value) }
Cmd $second 102
Check 'second server is refused' ((Log $second) -match 'інший сервер')
$p2 | Stop-Process -Force

$before = Count $srv '← '
1..2 | % { foreach ($h in $c1, $c2) { [N]::PostMessageW($h, 0x111, [IntPtr]102, [IntPtr]::Zero) | Out-Null } }
Nap 3000
Check 'burst of 4 sends arrives completely' (((Count $srv '← ') - $before) -eq 4)

Cmd $srv 105
$total = Count $srv '← '
Cmd $c1 102
Cmd $srv 104
Check 'stop shows unread data' ((Count $srv '← ') -eq ($total + 1))
$errors = Count $c2 'сервер не запущено'
Cmd $c2 102
Check 'send after stop is rejected' ((Count $c2 'сервер не запущено') -eq ($errors + 1))
Cmd $srv 102; Cmd $srv 105
Cmd $c2 102
Check 'works after restart' ((Log $srv) -match '(?s)Проєкцію закрито.*Клієнт 2 \|')

Get-Process Server | Stop-Process -Force; Nap
Cmd $c1 102
Check 'send after server is killed is rejected' ((Count $c1 'сервер не запущено') -ge 2)

Fresh
Cmd $srv 102; Cmd $c1 102; Cmd $srv 104; Cmd $c2 102
Shot '4_stopped'

Get-Process Server, Client1, Client2 -ErrorAction SilentlyContinue | Stop-Process -Force
"TOTAL pass=$pass fail=$fail"
