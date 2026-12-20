# 参与开发

欢迎通过 [Issues](https://github.com/qishui-sir/WindowPinMenu/issues) 反馈问题或提出建议。报告问题时请注明 Windows 版本、应用名称、复现步骤和预期结果。截图请遮挡私人窗口标题。

## 构建环境

- Windows 10 或 11 x64，配备 .NET Framework 4.8 和 Windows PowerShell 5.1。
- Visual Studio 2022 或 Build Tools，安装「使用 C++ 的桌面开发」工作负载，包含 MSVC x64 和 Windows SDK。
- 64 位 Python 3.10 或以上版本，不需要第三方 Python 依赖。

在仓库根目录运行以下命令。

```powershell
python build.py
```

构建程序读取 `VERSION`，将带版本号的源码副本和中间文件写入 `build/<版本>/`，把 MSI 放到 `dist/`。构建过程不会安装程序。请编辑 `src/` 下的原始文件。

| 文件 | 功能 |
| --- | --- |
| `src/WindowPinMenu.cpp` | 后台进程、系统菜单、快捷键和托盘 |
| `src/Desktop.cs` | 枚举窗口、调用 Windows 接口 |
| `src/Panel.xaml`、`src/Panel.cs` | 面板布局与拖放、键盘交互 |
| `src/package.py` | 生成 MSI 安装包 |

## 提交修改

1. Fork 仓库并克隆自己的副本，从 `main` 新建一个短期分支，如 `git switch -c fix/window-order`。
2. 修改源码，运行构建。测试前请从托盘退出旧版，避免单实例机制把操作转发给旧进程。
3. 在 `build/<版本>/` 中运行 `WindowLayers.exe`。用两个测试窗口检查置顶、取消置顶、拖动排序、关闭面板和退出后台。涉及安装包的修改，请在独立测试环境验证安装与卸载。
4. 用 `git diff` 检查修改，提交相关文件并推送分支，向本仓库的 `main` 发起 Pull Request。请注明实际测试过的系统和场景。

## 版本约定

修复问题递增补丁号，增加兼容功能递增次版本号，不兼容改动递增主版本号。发布时由维护者更新 `VERSION`、README 和更新日志。Git 标签采用 `v主版本.次版本.补丁号`，例如 `v2.0.0`。

当前打包脚本未实现跨版本自动升级。测试新版前请先卸载旧 MSI 版本，避免多个安装记录共用程序目录。
