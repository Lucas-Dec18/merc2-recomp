# Captura so a janela do jogo com PrintWindow (PW_RENDERFULLCONTENT); nunca a tela.
# Se a janela estiver minimizada, restaura SEM ativar (nao rouba o foco), captura e minimiza de novo.
# Uso: captura.ps1 <saida.png> [processo]
param([string]$Out, [string]$Proc = 'merc2')
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;using System.Runtime.InteropServices;
public class PW{[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out RECT r);
[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint f);
[DllImport("user32.dll")]public static extern bool IsIconic(IntPtr h);
[DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int c);
public struct RECT{public int L,T,R,B;}}
"@
$p = Get-Process $Proc -ErrorAction Stop | ? { $_.MainWindowHandle -ne 0 } | Select -First 1
$h = $p.MainWindowHandle
$min = [PW]::IsIconic($h)
if ($min) { [PW]::ShowWindow($h, 4) | Out-Null; Start-Sleep -Milliseconds 700 }   # SW_SHOWNOACTIVATE
$r = New-Object PW+RECT; [PW]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $hh = $r.B - $r.T
$b = New-Object Drawing.Bitmap $w, $hh; $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
$ok = [PW]::PrintWindow($h, $dc, 2); $g.ReleaseHdc($dc)
if ($min) { [PW]::ShowWindow($h, 7) | Out-Null }   # SW_SHOWMINNOACTIVE
$b.Save($Out); "$ok $w x $hh (minimizada=$min)"
