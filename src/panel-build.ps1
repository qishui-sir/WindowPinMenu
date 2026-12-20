$ErrorActionPreference="Stop"
Set-Location -LiteralPath $PSScriptRoot
$net="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
& "$net\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 /out:WindowLayers.exe /win32icon:WindowPinMenu.ico /resource:Panel.xaml,Panel.xaml "/r:$net\WPF\WindowsBase.dll" "/r:$net\WPF\PresentationCore.dll" "/r:$net\WPF\PresentationFramework.dll" "/r:$net\WPF\UIAutomationTypes.dll" "/r:$net\System.Xaml.dll" Desktop.cs Panel.cs
if($LASTEXITCODE){throw 'Panel build failed'}
