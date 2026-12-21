# WindowPinMenu

**English** · [简体中文](README.md) · [MIT license](LICENSE)

Keep a chart, video, or reference document in sight while you work in another app. When two pinned windows overlap, drag them into the order you want and lock it. You can scroll the PDF behind a MATLAB plot without covering the plot.

**Windows 10 and 11 (x64)** · [Download WindowPinMenu v2.0.1](https://github.com/qishui-sir/WindowPinMenu/releases/download/v2.0.1/WindowPinMenu-2.0.1-x64.msi) · [All releases](https://github.com/qishui-sir/WindowPinMenu/releases)

![Pin a window and drag it to the front of the list](docs/images/window-pin-menu-demo.gif)

## Get started

1. Download and run the MSI. If you have an earlier version, close the panel and exit WindowPinMenu from the system tray before upgrading.
2. Open **窗口置顶 2.0** on your desktop. The blue pin in the system tray opens the same panel.
3. Right-click an empty area of a window’s title bar and choose **置顶** (Always on Top). Choose it again to unpin. You can also press <kbd>Ctrl</kbd> + <kbd>Win</kbd> + <kbd>T</kbd>.

The v2.0.1 interface is in Simplified Chinese. The installer is unsigned. If Windows reports an unknown publisher, verify the download source and [compare the SHA-256 checksum](README.md#从源码构建) before installing.

## Control the order of pinned windows

Drag an item from **普通窗口** (Unpinned) to **已置顶** (Pinned). The blue line shows where it will land. **The first item is the frontmost window.** Drag an item back to unpin it.

Select **固定置顶顺序** (Lock pin order) to keep the relative order of windows pinned by WindowPinMenu. Other apps may manage their own windows independently.

| Action | Shortcut |
| --- | --- |
| Switch to the selected window | Double-click or press Enter |
| Select a window | ↑ or ↓ |
| Move a window up or down | Alt + ↑ or Alt + ↓ |
| Pin or unpin the selection | Space |
| Refresh the list | F5 |
| Cancel a drag or close the panel | Esc |

## System tray and startup

Closing the panel leaves your pins active. Right-click the blue pin to clear all pins, start the app at sign-in, or exit. Startup is off by default. Exiting removes the pins set by WindowPinMenu.

## Troubleshooting

- **No menu item?** Press <kbd>Alt</kbd> + <kbd>Space</kbd> to open the system menu, or use the panel. Custom title bars, elevated apps, and protected windows may limit these controls.
- **Shortcut already taken?** Another app may use Ctrl + Win + T. Try the title bar menu or the panel.
- **Missing desktop shortcut?** Run the same MSI again. It restores a missing shortcut without duplicating an existing one.
- **Want to pin a browser tab?** Drag the tab into a separate window first.

To uninstall, exit from the system tray, then remove **窗口置顶** in Windows Settings under **Apps**.

## Build from source

Install Visual Studio 2022 or Build Tools with Desktop development with C++, the Windows SDK, .NET Framework 4.8, Windows PowerShell 5.1, and 64-bit Python 3.10 or later.

```powershell
git clone https://github.com/qishui-sir/WindowPinMenu.git
Set-Location WindowPinMenu
python build.py
```

The installer appears in `dist/`. To [report an issue](https://github.com/qishui-sir/WindowPinMenu/issues), include your Windows version, the affected app, and steps to reproduce the problem. Hide private window titles in screenshots.
