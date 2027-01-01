# Run on a Windows desktop with the packaged build. Keys and client captures
# are scoped to the new game process. All progress goes to a disposable profile.
param([ValidateSet("Potato","Ultra")][string]$Tier='Potato',
      [switch]$TitleProbe,
      [string]$Archive=(Join-Path $PSScriptRoot '../../Builds/Windows-x64/Windows'))
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Archive).Path
$binary=Join-Path $root 'ChemistryLabUE5\Binaries\Win64\ChemistryLabUE5-Win64-Shipping.exe'
$launcher=Join-Path $root 'ChemistryLabUE5.exe'
if(Get-Process ChemistryLabUE5*,UnrealEditor* -ErrorAction SilentlyContinue){throw 'A game or editor instance is active'}
if(!(Test-Path -LiteralPath $binary)){throw 'Shipping executable missing'}
$work=Join-Path (Join-Path $PSScriptRoot '../Saved/Automation') ("Store-{0}" -f [guid]::NewGuid())
$saved=Join-Path $work 'Saved'
$null=New-Item -ItemType Directory -Path $saved
$work=(Resolve-Path -LiteralPath $work).Path
$profile=Join-Path $saved 'LabUserProfile.json'
'{"schemaVersion":2,"credits":200,"mode":"Synthesis","language":"vi","bStarted":false,"bReducedMotion":true}' | Set-Content -LiteralPath $profile -Encoding Ascii
Write-Output "Review $work"
$width=1280
$height=720
if ($TitleProbe) {
    $width=948
    $height=847
    (Get-Content -LiteralPath $profile -Raw).Replace('"vi"','"en"') | Set-Content -LiteralPath $profile -Encoding Ascii
}
Add-Type -ReferencedAssemblies "System.Drawing" -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Drawing;
using System.Drawing.Imaging;

public static class StoreReview
{
    [StructLayout(LayoutKind.Sequential)]
    struct Rect { public int left, top, right, bottom; }
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr mode);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out Rect r);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint type);
    static StoreReview() { SetThreadDpiAwarenessContext(new IntPtr(-1)); }

    static void Validate(IntPtr h, int expected)
    {
        uint pid;
        if (h==IntPtr.Zero || GetWindowThreadProcessId(h,out pid)==0 || pid != expected)
            throw new InvalidOperationException("Wrong game window");
    }
    public static void Key(IntPtr h, int expected, int key)
    {
        Validate(h,expected);
        int scan=(int)(MapVirtualKey((uint)key,0)<<16)|1;
        if (key>=0x21 && key<=0x28) scan|=1<<24;
        if(!PostMessage(h,0x100,(IntPtr)key,(IntPtr)scan)) throw new InvalidOperationException("Key down");
        System.Threading.Thread.Sleep(90);
        Validate(h,expected);
        if(!PostMessage(h,0x101,(IntPtr)key,(IntPtr)(scan | unchecked((int)0xc0000000)))) throw new InvalidOperationException("Key up");
    }
    public static int Capture(IntPtr h, int expected, string name, int width, int height)
    {
        Validate(h,expected);
        Rect r;
        if(!GetClientRect(h,out r) || r.right!=width || r.bottom!=height)
            throw new InvalidOperationException("Invalid game client size "+r.right+"x"+r.bottom);
        using(var bmp=new Bitmap(r.right,r.bottom,PixelFormat.Format24bppRgb))
        {
            using(var g=Graphics.FromImage(bmp))
            {
                IntPtr dc=g.GetHdc();
                try { if(!PrintWindow(h,dc,3)) throw new InvalidOperationException("Client capture failed"); }
                finally { g.ReleaseHdc(dc); }
            }
            if (name.Length>0) bmp.Save(name,ImageFormat.Png);
            int max=0;
            for(int y=8; y<height; y+=16)
                for(int x=8; x<width; x+=16) {
                    var color=bmp.GetPixel(x,y);
                    max=Math.Max(max,(color.R+color.G+color.B)/3);
                }
            return max;
        }
    }
}
'@
function Save-StoreScreen([string]$Name){
    $game.Refresh()
    if ($game.HasExited -or !$game.Responding){throw 'Game stopped'}
    $null=[StoreReview]::Capture($game.MainWindowHandle,$game.Id,(Join-Path $work ($Name+'.png')),$width,$height)
}
function Send-StoreKey([int]$Code){
    $game.Refresh()
    [StoreReview]::Key($game.MainWindowHandle,$game.Id,$Code)
    Start-Sleep -Milliseconds 450
}
$dx=if($Tier -eq 'Potato'){'-dx11'}else{'-dx12'}
$timer=[Diagnostics.Stopwatch]::StartNew()
$start=Get-Date
$userDirArgument='-UserDir="{0}"' -f $work
$launch=Start-Process -FilePath $launcher -WorkingDirectory $root -ArgumentList @($dx,"-Lab$Tier",'-windowed',"-ResX=$width","-ResY=$height",'-ForceRes','-NoSound','-unattended',$userDirArgument) -PassThru -WindowStyle Hidden
$game=$null
try {
    do {
        Start-Sleep -Milliseconds 500
        $game=Get-Process -Name 'ChemistryLabUE5-Win64-Shipping' -ErrorAction SilentlyContinue |
            Where-Object { $_.Path -eq $binary -and $_.StartTime -ge $start.AddSeconds(-1) } |
            Select-Object -First 1
    }while(!$game -and ((Get-Date)-$start).TotalSeconds -lt 30)
    if(!$game){throw 'Shipping did not start'}
    $null=$game.Handle
    do {
        Start-Sleep -Milliseconds 500
        $game.Refresh()
        if($game.HasExited){throw 'Shipping exited early'}
    }while(!$game.MainWindowHandle -and ((Get-Date)-$start).TotalSeconds -lt 60)
    if(!$game.MainWindowHandle){throw 'Missing game window'}
    $argsForTest=(Get-CimInstance Win32_Process -Filter "ProcessId=$($game.Id)").CommandLine
    if(!$argsForTest -or !$argsForTest.Contains($work)){throw 'Test profile directory not set'}
    if ($TitleProbe) {
        # Only sample the test process. PrintWindow may block during loading, so keep both timestamps.
        $dest=Join-Path $PSScriptRoot "../../Reports/VisualReview/Shipping/$($dx.TrimStart('-').ToUpperInvariant())/Narrow"
        $null=New-Item -ItemType Directory -Force -Path $dest
        $seen=$timer.ElapsedMilliseconds
        $samples=while ($timer.ElapsedMilliseconds -lt $seen+16000) {
            $game.Refresh()
            if ($game.HasExited) {throw 'Shipping exited during title probe'}
            $before=$timer.ElapsedMilliseconds
            try {
                $peak=[StoreReview]::Capture($game.MainWindowHandle,$game.Id,'',$width,$height)
            } catch {
                # The engine replaces the splash window with a new client during startup.
                if ($before -gt $seen+8000) {throw}
                Start-Sleep -Milliseconds 100
                continue
            }
            [pscustomobject]@{start_ms=$before; end_ms=$timer.ElapsedMilliseconds; peak=$peak}
            Start-Sleep -Milliseconds 100
        }
        $samples | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dest 'startup.json') -Encoding UTF8
        Save-StoreScreen '43_Title'
        Copy-Item -LiteralPath (Join-Path $work '43_Title.png') -Destination $dest
        Write-Output "Title captured in $dest"
        return
    }
    Start-Sleep -Seconds 16
    Save-StoreScreen '43_Title'
    Send-StoreKey 13  # Start
    Save-StoreScreen '07_Lobby'
    # A fresh lobby has Tutorial, Sandbox, Career and then the store.
    1..4 | ForEach-Object { Send-StoreKey 9 }
    Send-StoreKey 13
    Start-Sleep -Milliseconds 500
    Save-StoreScreen '10_Shop'
    Send-StoreKey 34
    Save-StoreScreen '20_Equipment_Shop'
    Send-StoreKey 35
    Send-StoreKey 13
    Save-StoreScreen '80_Mortar'
    # Back, three categories, photo, previous, next, lesson, purchase.
    1..9 | ForEach-Object { Send-StoreKey 9 }
    Send-StoreKey 13
    Start-Sleep -Milliseconds 600
    Save-StoreScreen '81_Transaction'
    Send-StoreKey 27
    Save-StoreScreen '79_Equipment_Last'
    Send-StoreKey 34
    Save-StoreScreen '48_Protection'
    Send-StoreKey 27
    # The unopened save still starts the lobby on the tutorial.
    1..3 | ForEach-Object { Send-StoreKey 9 }
    Send-StoreKey 13
    Save-StoreScreen '82_Jobs'
    # Back, shop, help, two career modes, PPE and the first job.
    1..7 | ForEach-Object { Send-StoreKey 9 }
    Send-StoreKey 13
    Save-StoreScreen '83_Jobs_Collapsed'
    # Tab must skip the collapsed action and land on the next job.
    Send-StoreKey 9
    Send-StoreKey 13
    Save-StoreScreen '84_Jobs_Second'
    # Move past the open action, then reach the last available job.
    1..8 | ForEach-Object { Send-StoreKey 9 }
    Send-StoreKey 13
    Start-Sleep -Milliseconds 600
    Save-StoreScreen '85_Jobs_Last'
} finally {
    if($game -and !$game.HasExited -and $game.Path -eq $binary){
        $game.Refresh()
        if(!$game.CloseMainWindow() -or !$game.WaitForExit(60000)){throw 'Could not close test window'}
        if(!$launch.WaitForExit(15000)){throw 'Bootstrap did not exit'}
        if($game.ExitCode -ne 0 -or $launch.ExitCode -ne 0){throw 'Abnormal game exit'}
    }
}
python (Join-Path $PSScriptRoot 'verify_ui_review.py') --shipping-shop $work $Tier
if ($LASTEXITCODE) { throw 'Shipping store verification failed' }
