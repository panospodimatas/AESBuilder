# AESBuilder

🌐 **Website: [panospodimatas.github.io/GemX/aesbuilder](https://panospodimatas.github.io/GemX/aesbuilder/)** · 🗺️ **[Roadmap](https://panospodimatas.github.io/GemX/#roadmap)**

An IDE in the manner of C++Builder and NappBuilder (code editor, form designer, Object Inspector,
build, run, debug) for AESXCL programs: components modelled on the VCL's, on the AES and VDI, in each
operating system's own look, from one source (AES-X).

AESBuilder is itself an AESXCL program in C. Forms are `.xfm` files in Delphi's text form format (Delphi's
text `.dfm` files open too); C comes first, then C++ (C++Builder's model), Pascal (Delphi's), Basic (VB6's) and
Ada.

<p align="center"><a href="https://panospodimatas.github.io/GemX/aesbuilder/"><img src="https://panospodimatas.github.io/GemX/images/gemx-desktop.png" alt="The GemX Desktop with Calendar, Notepad and Activity open: AES-X programs, the kind AESBuilder makes" width="90%"></a></p>
<p align="center"><em>The kind of program you build: GemX's Calendar, Notepad and Activity are AES-X programs.</em></p>

Status: B8 (Windows): projects (`.axproj`), Scintilla editor pages, Build and Run with the AESXCL SDK,
compiler messages that open the file at the line; the form designer (`.xfm` forms, Tool Palette, Object
Inspector, Structure view); forms made as C at each build, handlers' stubs in each form's unit; C++ projects as
C++Builder's (`Unit1.cpp`, `Unit1.h` with its `__published` section kept by the IDE, `TForm1::Button1Click`); Basic
projects as VB6's on gxBasic (`Form1.frm` beside `Form1.xfm`, `Button1_Click`); Pascal projects as Delphi's on
gxPascal (`Project1.dpr`, `Unit1.pas` with its class and uses kept by the IDE, `TForm1.Button1Click`);
Ada projects on gxAda (`hello.adb`, the package `Unit1` in `unit1.ads` and `unit1.adb`, `Button1_Click`), if gxAda is there;
code intelligence by clangd, for Ada by AdaCore's Ada Language Server (errors as typed, completion, parameters, Alt+Up); the integrated debugger (lldb-dap:
breakpoints, stepping, local variables, call stack); laid out as C++Builder is; a bundle that runs on a PC with no
compiler (AESBuilder, the SDK and a trimmed llvm-mingw in one folder). See [doc/plan.md](doc/plan.md).

## Building and testing

```
.\build.ps1 [-Sdk <the AESXCL SDK's folder>] [-GxAda <gxAda's folder>] [-Console]
.\tests\test.ps1                                 # .\tests\ada.ps1: Ada's part alone
.\tools\make-dist.ps1 [-Dest <folder>] [-Zip]     # the bundle (D:\claudelocal\dist\AESBuilder)
.\tests\dist.ps1                                 # the bundle as on a PC with no compiler
```

The SDK comes from AES-X (`spike\build.ps1` makes `spike\out\sdk`). AESBuilder finds it at run time
through `AESXCL_SDK`, else an `sdk` folder beside `aesbuilder.exe`, else the one it was built with.
gxAda, for Ada projects, comes from AES-X too (`lang\doc\gxada.md`): `GXADA_HOME`, else `sdk\ada` beside `aesbuilder.exe`,
else the folder it was built with (`-GxAda`). `tools\make-packages.py`'s
AESBuilder has it.

On Windows, AESBuilder is one zip to unpack into a folder: the compilers for Windows x64 (C, C++, Basic, Pascal and Ada)
and for the web (C, C++, Basic and Pascal) are in it, and nothing has to be downloaded for them. **Tools > Options > Compilers**
downloads and installs those for the other systems, from AES-X's GitHub releases:

```
py tools\make-packages.py                        # AESBuilder and one zip per system, from make-dist.ps1 -Targets all
py tools\licences.py sources                     # the source archives that go beside them (their GPL and LGPL parts')
.\tests\packages.ps1 [-All]                      # downloaded and installed from a server on this PC
```

`aesbuilder [project.axproj | file ...]` opens what it is given. A project file is plain text:

```
name = Hello
output = Hello.exe
cflags = -O1 -Wall
gui = 1
file = main.c
```

C++Builder and Delphi are trademarks of Embarcadero Technologies, Inc., and VCL is the name of their component
library; Visual Basic is a trademark of Microsoft Corporation. AESBuilder is not affiliated with or endorsed by
either company. Their names are used here only to say what AESBuilder works like and what it is compatible with;
it contains none of their code.

Licence: GPL-2.0-or-later.
