# WindowPinMenu · 窗口置顶

[简体中文](#快速开始) · [English guide](README.en.md) · [MIT](LICENSE)

**把常用窗口留在最前面，多个窗口重叠时也能自己排顺序。** 右键单击 Windows 标题栏即可置顶。在管理面板中拖动窗口、锁定顺序，就能一边翻阅 PDF，一边让 MATLAB 图窗保持在它上方。

**Pin windows and choose which one stays in front.** WindowPinMenu adds an Always on Top option to the Windows title bar menu. Drag pinned windows into order and lock that order to keep a chart above a PDF, even while you scroll through the document.

**v2.1.1** · Windows 10 / 11 (x64) · 简体中文 / English

[下载 / Download Windows x64 MSI](https://github.com/qishui-sir/WindowPinMenu/releases/download/v2.1.1/WindowPinMenu-2.1.1-x64.msi) · [Releases](https://github.com/qishui-sir/WindowPinMenu/releases/latest) · [更新日志](CHANGELOG.md) · [参与开发](CONTRIBUTING.md)

**切换语言** · 在管理面板右上角点击 **设置**，或右键单击托盘图钉并打开 **设置**，选择 **简体中文** 或 **English**。首次运行跟随 Windows 显示语言，非中文系统默认使用英文。手动切换后会自动保存，无需重启。

**Switch languages** · Click **设置** (Settings) in the top right of the panel or open it from the tray menu. Select **English** or **简体中文**. Your choice takes effect immediately and is saved for the next launch.

![置顶窗口并调整顺序 / Pin and reorder windows](docs/images/window-pin-menu-demo.gif)

## 操作界面

想让 MATLAB 图窗始终显示在 PDF 上方？先把 PDF 阅读器置顶，再把 MATLAB 图窗从「普通窗口」拖到「已置顶」列表的第一位。看到蓝线后松开鼠标，勾选「固定置顶顺序」。

| ① 拖动图窗到 PDF 上方 · 简体中文 | ② 固定置顶顺序 · English |
| :---: | :---: |
| ![拖动 MATLAB 图窗时，蓝线标出 PDF 上方的插入位置](docs/images/drag-to-pin.png) | ![勾选固定置顶顺序后，MATLAB 位于第 1 层，PDF 位于第 2 层](docs/images/pin-order.png) |

图中使用示例窗口。点击图片可查看大图。

## 快速开始

1. 从上方链接下载 MSI 安装包，或在 Releases 页面的 Assets 中选择以 .msi 结尾的文件。
2. 双击 `WindowPinMenu-2.1.1-x64.msi` 完成安装。
3. 双击桌面的 **WinPinMenu** 打开管理面板。
4. 在「普通窗口」里找到目标窗口，拖到「已置顶」。再切换到其他应用，检查小窗口是否仍在前面。

安装包包含管理面板和后台程序，无需安装旧版或开发工具。

**从 v2.0.x 或 v2.1.0 升级**时，请先关闭面板并从托盘退出程序，然后直接双击新版 MSI，无需卸载旧版。桌面快捷方式由「窗口置顶 2.0」改为 **WinPinMenu**，登录自启设置保持不变。

> [!NOTE]
> 当前版本未进行代码签名。如果 Windows 提示“未知发布者”，请先核实安装包的来源。受管理的设备请遵循所在组织的软件安装要求。

## 三种置顶方式

| 方式 | 置顶 | 取消置顶 |
| --- | --- | --- |
| 标题栏菜单 | 右键单击标题栏空白处，选择「最大化」下方的「置顶」 | 再次选择已打勾的「置顶」 |
| 全局快捷键 | 激活目标窗口，按 <kbd>Ctrl</kbd> + <kbd>Win</kbd> + <kbd>T</kbd> | 再按一次 |
| 管理面板 | 拖到「已置顶」，或点击「置顶」 | 拖回「普通窗口」，或点击「取消置顶」 |

## 多个窗口怎么排序

在「已置顶」里按住窗口名称或左侧的六个点，上下拖动。蓝线表示松开鼠标后的插入位置。**第 1 层在最前面。**

如果想让两个窗口交换层级，把下方的条目拖到上方即可。勾选左下角的 **固定置顶顺序** 后，即使点击下层窗口，上层窗口也会保持在前面。

固定顺序只影响通过本工具置顶的窗口。普通窗口仍可随点击切换前后顺序。关闭面板后，置顶和排序继续生效。退出后台程序会取消本工具设置的置顶，重新打开的应用窗口需要重新设置。

## 面板操作

| 操作 | 功能 |
| --- | --- |
| 双击条目或按 <kbd>Enter</kbd> | 切换到选中的窗口，已最小化的窗口会还原 |
| <kbd>↑</kbd> / <kbd>↓</kbd> | 选择上一个或下一个窗口 |
| <kbd>Alt</kbd> + <kbd>↑</kbd> / <kbd>↓</kbd> | 上移或下移选中的条目 |
| <kbd>空格</kbd> | 切换选中窗口的置顶状态 |
| <kbd>F5</kbd> | 刷新窗口列表 |
| <kbd>Esc</kbd> | 拖动时取消操作，其他时候关闭面板 |

## 托盘与自动启动

在任务栏通知区域找到蓝色图钉。如果看不到，请展开隐藏的图标。

- **单击图钉**可重新打开管理面板。
- **右键单击图钉**可取消本工具设置的全部置顶、设置登录自启或退出程序。
- **登录时自动启动**默认关闭。开启后，登录 Windows 时只启动后台程序，面板按需打开。

## 常见问题

**桌面快捷方式误删了怎么办？**

再次双击 `WindowPinMenu-2.1.1-x64.msi` 即可。安装程序会补回缺失的桌面快捷方式、安装路径配置和程序文件。已有的同名快捷方式会保留。如果你把快捷方式改了名或移到了其他文件夹，安装程序会在桌面补回默认名称的图标。

**右键菜单里没有“置顶”怎么办？**

先确认蓝色图钉正在托盘中显示。部分应用使用自定义标题栏，可尝试按 <kbd>Alt</kbd> + <kbd>空格</kbd> 打开系统菜单，或直接使用全局快捷键和管理面板。

**可以只置顶浏览器里的一个标签页吗？**

置顶以独立窗口为单位。同一窗口中的标签页共用一个层级。可以先把目标标签页拖出浏览器，成为独立窗口后再置顶。

**为什么个别窗口无法置顶或排序？**

以管理员权限运行的窗口、受保护的窗口，以及自行控制层级的应用，可能不接受调整。

## 卸载

关闭管理面板，右键单击托盘图钉，选择「退出窗口置顶」。然后在 Windows 设置的「应用」列表中找到「窗口置顶」，选择「卸载」。

## 从源码构建

在安装了 Visual Studio C++ 工具链、Windows SDK 和 64 位 Python 3.10+ 的 Windows 电脑上运行以下命令。

```powershell
git clone https://github.com/qishui-sir/WindowPinMenu.git
Set-Location WindowPinMenu
python build.py
```

安装包生成在 `dist/` 目录。详见[构建说明与贡献指南](CONTRIBUTING.md)。

<details>
<summary>校验 v2.1.1 发布的 MSI 文件</summary>

在下载目录打开 PowerShell，运行以下命令。

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath '.\WindowPinMenu-2.1.1-x64.msi'
```

发布文件的 SHA-256 值为

```text
7C8516A399C451F3634753454142F0FFE0E834A35C33DD8214A1356DAEF1E04C
```

自行编译的文件会因编译时间和安装包标识不同而产生不同的校验值。

</details>
