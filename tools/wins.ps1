# List (and optionally screenshot) the top-level windows of a process id.
param([int]$Id,[string]$Shot)
Add-Type -ReferencedAssemblies System.Drawing @'
using System;using System.Text;using System.Collections.Generic;using System.Runtime.InteropServices;
public static class W{ public delegate bool P(IntPtr h,IntPtr l);
[DllImport("user32.dll")]public static extern bool EnumWindows(P p,IntPtr l);
[DllImport("user32.dll")]public static extern bool EnumChildWindows(IntPtr h,P p,IntPtr l);
[DllImport("user32.dll")]public static extern uint GetWindowThreadProcessId(IntPtr h,out uint id);
[DllImport("user32.dll")]public static extern bool IsWindowVisible(IntPtr h);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern int GetWindowTextW(IntPtr h,StringBuilder s,int n);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern int GetClassNameW(IntPtr h,StringBuilder s,int n);
[StructLayout(LayoutKind.Sequential)]public struct R{public int l,t,r,b;}
[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out R r);
[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint f);
public static string D(IntPtr h){var a=new StringBuilder(300);var b=new StringBuilder(300);GetWindowTextW(h,a,300);GetClassNameW(h,b,300);R r;GetWindowRect(h,out r);return h+" ["+b+"] '"+a+"' "+r.l+","+r.t+" "+(r.r-r.l)+"x"+(r.b-r.t)+(IsWindowVisible(h)?"":" hidden");}
public static List<IntPtr> T(uint id){var o=new List<IntPtr>();EnumWindows((h,l)=>{uint q;GetWindowThreadProcessId(h,out q);if(q==id)o.Add(h);return true;},IntPtr.Zero);return o;}
public static List<IntPtr> C(IntPtr p){var o=new List<IntPtr>();EnumChildWindows(p,(h,l)=>{o.Add(h);return true;},IntPtr.Zero);return o;}
public static void S(IntPtr h,string f){R r;GetWindowRect(h,out r);using(var b=new System.Drawing.Bitmap(Math.Max(1,r.r-r.l),Math.Max(1,r.b-r.t))){using(var g=System.Drawing.Graphics.FromImage(b)){var d=g.GetHdc();PrintWindow(h,d,2);g.ReleaseHdc(d);}b.Save(f);}}
}
'@
$n=0
foreach($h in [W]::T($Id)){ if([W]::IsWindowVisible($h)){ [W]::D($h); foreach($c in [W]::C($h)){ '   '+[W]::D($c) }; if($Shot){ [W]::S($h,"$Shot$n.png"); $n++ } } }
