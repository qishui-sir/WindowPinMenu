"""Build both Windows x64 programs and a per-user MSI, without installing it."""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
SRC = ROOT / "src"
OUT = ROOT / "dist"


def compiler_environment():
    env = os.environ.copy()
    pf = Path(os.environ["ProgramFiles(x86)"])
    vswhere = pf / "Microsoft Visual Studio/Installer/vswhere.exe"
    if not vswhere.is_file():
        sys.exit("Install Visual Studio 2022 or Build Tools with Desktop development with C++.")
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires",
         "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath", "-utf8"],
        encoding="utf-8-sig").strip()
    if not vs:
        sys.exit("MSVC x64 tools not found.")
    vc = Path(vs) / "VC"
    toolset = (vc / "Auxiliary/Build/Microsoft.VCToolsVersion.default.txt").read_text().strip()
    msvc = vc / "Tools/MSVC" / toolset
    sdk = pf / "Windows Kits/10"
    versions = [p.name for p in (sdk / "Include").glob("10.*")
                if (p / "um/Windows.h").exists()
                and (sdk / "bin" / p.name / "x64/rc.exe").exists()
                and (sdk / "Lib" / p.name / "ucrt/x64/ucrt.lib").exists()]
    if not versions:
        sys.exit("Windows 10/11 SDK with x64 tools not found.")
    version = max(versions, key=lambda v: tuple(map(int, v.split("."))))
    include, lib = sdk / "Include" / version, sdk / "Lib" / version
    env["INCLUDE"] = os.pathsep.join(map(str, [msvc / "include", include / "ucrt", include / "um", include / "shared"]))
    env["LIB"] = os.pathsep.join(map(str, [msvc / "lib/x64", lib / "ucrt/x64", lib / "um/x64"]))
    env["PATH"] = os.pathsep.join(map(str, [msvc / "bin/Hostx64/x64", sdk / "bin" / version / "x64", env["PATH"]]))
    return env


def build():
    if sys.platform != "win32" or sys.maxsize < 2**32:
        sys.exit("Use 64-bit Python on Windows.")
    version = (ROOT / "VERSION").read_text(encoding="utf-8-sig").strip()
    if not re.fullmatch(r"(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)", version):
        sys.exit("VERSION must be MAJOR.MINOR.PATCH.")
    if any(n > cap for n, cap in zip(map(int, version.split(".")), [255, 255, 65534])):
        sys.exit("Version number exceeds supported range.")
    display = "2.0" if version == "2.0.0" else version
    env = compiler_environment()
    stage = ROOT / "build" / version
    stage.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(exist_ok=True)
    for path in SRC.iterdir():
        if path.suffix in (".cpp", ".cs", ".rc", ".py"):
            data = path.read_text(encoding="utf-8-sig")
            for token, value in (("@VERSION@", version), ("@DISPLAY@", display),
                                 ("@RCVERSION@", version.replace(".", ",") + ",0")):
                data = data.replace(token, value)
            (stage / path.name).write_text(data, encoding="utf-8", newline="\n")
        elif path.suffix in (".ico", ".ps1", ".xaml"):
            shutil.copyfile(path, stage / path.name)

    def run(program, *args):
        command = shutil.which(program, path=env["PATH"])
        if not command:
            sys.exit(f"Missing tool: {program}")
        subprocess.run([command, *args], cwd=stage, env=env, check=True)

    run("rc.exe", "/nologo", "/c65001", "WindowPinMenu.rc")
    run("cl.exe", "/nologo", "/utf-8", "/std:c++17", "/EHsc", "/MT", "/W4", "/O2",
        "/GS", "/guard:cf", "/DUNICODE", "/D_UNICODE", "WindowPinMenu.cpp",
        "WindowPinMenu.res", "user32.lib", "gdi32.lib", "advapi32.lib", "ole32.lib",
        "shell32.lib", "uuid.lib", "dwmapi.lib", "/link", "/OPT:REF", "/OPT:ICF",
        "/GUARD:CF", "/SUBSYSTEM:WINDOWS")
    run("powershell.exe", "-NoProfile", "-File", "panel-build.ps1")
    run(sys.executable, "package.py")
    msi = "WindowPinMenu-" + display + "-x64.msi"
    shutil.copyfile(stage / msi, OUT / msi)
    print("Built", OUT / msi)


if __name__ == "__main__":
    build()
