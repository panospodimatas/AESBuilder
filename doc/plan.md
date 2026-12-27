# AESBuilder: plan (2026-12-03)

AESBuilder is an IDE like NappBuilder and C++Builder, built on the AESXCL SDK (AES-X:
the VCL's components on the AES and VDI, in each OS's current theme). It is written in C with
AESXCL, so it runs wherever AESXCL runs: Windows first, then GemX, Linux and the BSDs, macOS and
the web as AES-X's shells arrive (its phases A7 to A10).

## Decisions (the user, 2026-12-03)

- **Its own repository** (this one), using the AESXCL SDK from AES-X as NappBuilder used
  NAppGUI. AESXCL's own changes (components the IDE needs) go into AES-X.
- **The code editor is Scintilla**, as an AESXCL component (`AX_CODEEDIT`, like Delphi's
  `TSynEdit`). Scintilla's core is portable and each system has a platform for it: Win32's
  `ScintillaWin` on Windows, GemX's own (`apps/notepad`: `PlatGemX.cxx`, `ScintillaOT.cxx`, on
  cairo) for GemX and later Linux and the BSDs, `ScintillaCocoa` on macOS.
- **C first, Delphi-style text forms.** A form is a `.xfm` file (the name: the user, 2026-12-03) in the text
  format Delphi and C++Builder write their `.dfm` files in (`object Form1: TForm1 ... object Button1: TButton
  ... end end`), with the VCL's class and property names; Delphi's text `.dfm` files open too. AESBuilder
  generates the AESXCL C that builds it. C++ (C++Builder's model, after AESXCL's A4), Pascal (Delphi's) and
  Basic (VB6's) come later on the same form files.

## Phases

| Phase | Content | Done when |
|-------|---------|-----------|
| B0 | This repository, the plan | pushed |
| B1 | `AX_CODEEDIT` in AESXCL (AES-X, branch `codeedit`): Scintilla as a native child of the AES window on Windows (the shell places, shows and hides it with its control; keys the editor does not own go to the AES, so menu shortcuts work), Lexilla's C/C++ lexer, line numbers, the theme's colours, `OnChange`; a demo and a test | a C file opens, is coloured, edited and saved in an AESXCL demo |
| B2 | The IDE shell: main form (menu, tool bar, project files, editor pages, messages, status bar), the project file (`.axproj`), New/Open/Save, Build and Run with the SDK's `aesxcl-cc`, compiler messages that open the file at the line | AESBuilder builds and runs an AESXCL program made in it |
| B3 | The form designer: palette, the design surface (the real AESXCL controls with grips: select, move, size, drop, delete, undo), the Object Inspector (properties and events), the Structure view; `.xfm` read and written | a form is designed, saved and opened again |
| B4 | Code from forms: each `.xfm` gives a generated C part (the controls, their properties, the handlers' connections) and handler stubs in the form's own `.c`, kept in step both ways as NappBuilder's I4 | a designed form with handlers builds and runs |
| B5 | Code intelligence: clangd (completion, signatures, diagnostics, go to definition), from NappBuilder's `lsp.c`, `rpc.c`, `json.c` | as NappBuilder's |
| B6 | The debugger: lldb-dap (breakpoints, stepping, locals, call stack), from NappBuilder's `dap.c`, `debug.c` | as NappBuilder's |
| B7 | More languages on the same forms: C++ (C++Builder's classes, after AESXCL's A4), Pascal and Basic (after A5) | each language's form runs |
| B8 | The bundle: AESBuilder, the SDK and a trimmed llvm-mingw in one folder, as NappBuilder's `make-dist` | runs on a PC with no compiler |
| B9 | Cross-compiling from Windows for GemX, Linux, FreeBSD, NetBSD and the web on every CPU they have (macOS later), Run on the target over SSH, and one zip with everything (see "B9" below) | the all-targets zip, unzipped anywhere, builds every target and runs each where there is a machine for it |
| B10 | AESBuilder on GemX: an app in `/Applications`, its compilers and cross kits in GemX's Developer component, projects in `~/Developer` (see "B10" below); after B9 | AESBuilder on GemX designs, builds, runs and debugs a forms program and cross-builds for every target B9 has |
| B11 | Basic and Pascal for every target (see "B11" below; AES-X's A11 makes their run times for each) | a Basic and a Pascal project, console and forms, build for every installed target |
| B13 | AESBuilder on Atari TOS: a GEM program for the TT and Falcon (68020-60, FreeMiNT, XaAES) that builds native TOS programs only (see "B13" below); after B9l | AESBuilder on the Atari designs, builds and runs a TOS program |
| B15 | Ada on gxAda (AES-X's): projects, forms, every target gxAda has, the debugger, code help (see "B15" below) | an Ada project, console and forms, is designed, built, run and debugged |
| B16 | AESBuilder with its own system's compilers only; the others downloaded and installed by it (see "B16" below) | on a PC with no compiler: a system chosen in Options is installed, and a program in each language is built for it |
| B14 | Colours, themes and the editor's and shell's font: one colour-scheme format for AESBuilder, GemX's Notepad and console (see "B14" below) | a font and a scheme chosen show in all three without a restart |

## Progress

- **B0** a98a77c (2026-12-03): this repository and the plan.
- **B1** done 2026-12-03 in AES-X, branch `codeedit` (b395a70, pushed, not merged): `axcode.h`,
  `aesxcl\ax_code.c` (portable, Scintilla by its messages), `ax_code_win.c` (Scintilla's Win32 window in the AES
  window), the shell's native-child support in `spike\aes_win.c`, `demo\code.c` and the `code-edit` test;
  731ff2e: the keys reach Scintilla when a just-opened page has the focus.
- **B2** done 2026-12-03 (branch `b2`): `src\main.c` (the main form: menus, tool bar, project list, editor pages,
  messages, status bar), `project.c` (`.axproj`), `editor.c` (pages, one `TCodeEdit` each), `build.c` (`aesxcl-cc`,
  output read as it comes, messages that open the file at the line, errors marked, the first one shown),
  `proc_win.c`, `dialogs.c` (Find, Go to line, New project, New file as AESXCL modal forms; GEM's alerts; the
  AES's file selector), `script.c` (`AESB_SCRIPT`, the tests' steps). `tests\test.ps1`: build, errors (fixed,
  rebuilt, run), keys (F9 and Ctrl+S from inside Scintilla), ask-save on closing; all pass.
  Not yet: a Save As dialog (AESXCL's A3d brings TSaveDialog), project options as a form, recent files.
- **B3** done 2026-12-03 (branch `b3`): `src\xfm.c` (`.xfm`, Delphi's text form format, read and written as Delphi writes it,
  unknown values kept as text; `tests\xfmtest.c`), `dclass.c` (31 VCL classes: kind, palette page, properties with
  their types, defaults and AESXCL setters, events), `designer.c` (the form as real AESXCL controls on a surface, a
  `TPaintBox` overlay over it: select, Shift+click, move and size on an 8-pixel grid, drop from the palette,
  Delete, Ctrl/Shift+arrows, Escape, copy/cut/paste as `.xfm` text, undo/redo, a page control's new page, the
  default event's handler name on a double click), `panes.c` (Structure, Object Inspector with Properties and Events
  and a String List Editor, Tool Palette), Alt+F12 form/text, File > New Form. AESXCL got `TPaintBox` for it
  (`codeedit` 59f4274, merged into a3). Tests: xfm, designer, designer-file, designer-mouse, form-text.
  Not yet: rubber-band selection, alignment palette, a grid in the Inspector (list + value field now), menus'
  designer, collections (TStatusBar's Panels), the code (B4). Children are not clipped to their parent's box
  (AESXCL's known gap), so a control past the form's edge shows outside it.
- **B4** done 2026-12-03 (branch `b4`): `src\xfmgen.c` makes each project form C at each build: `gen\Form1.h`
  (`typedef struct TForm1` with a field per component, `extern TForm1 Form1`, `Form1_Create`, the handlers'
  prototypes) and `gen\Form1_xfm.c` (the controls made, the properties set by AESXCL's setters and constants, the
  handlers connected); `gen\forms.h`/`forms_xfm.c`: `Application_CreateForms` (the first form the main one). Handlers
  are `Form1_<the .xfm's name>` in the form's unit `Form1.c` (C++Builder's `TForm1::Button1Click`). `code.c`: a
  handler named in the designer (double click, the Events) gets its stub with the event's parameters, the unit shown
  at its body. New Project makes a forms program (`main.c`, `Form1.xfm`, `Form1.c`); New Form makes its unit.
  Tests: new-project, new-project-gen, form-program-build and -run (the built program clicked, its output read),
  stubs. Not yet: renaming a component or handler in the code, OnDestroy, menus' items, collections.
- **B5** done 2026-12-03 (branch `b5`): clangd (llvm-mingw's) for the open project: `src\json.c` (JSON read and written),
  `lsp.c` (LSP over clangd's input and output, read from a timer, never waited for; UTF-8 positions),
  `intel.c` (the documents kept in step, 300 ms after a change and only when the text differs; diagnostics as
  squiggles and their message when the mouse rests; completions after two letters of a word, '.', '->', Ctrl+Space;
  the call's parameters on '(' and ',' with the current one lit; F12 the definition), `compile_commands.json` in the
  project's gen folder (the SDK's and gen's include folders; the forms' made sources too; their headers made when a
  project opens and a form is saved). TCodeEdit gives the program Scintilla's notifications (`codeedit` c966389).
  Tests: intel, intel-keys (Ctrl+Space and F12 typed inside Scintilla). Not yet: hover help, find references,
  rename, a file outside a project (clangd only runs for a project).
- **UI** done 2026-12-03 (branch `ui`): the user asked for C++Builder's look. `icons.c` (AESBuilder's own 16x16
  icons, drawn in code), `dock.c` (panes with a title bar and a close button; the View menu shows them again), the
  Structure and the Palette as icon trees (the Palette with a search box), the Projects tree (the program, its build
  configuration and target platform, the files: a unit with its form under it), `inspector.c` (the Object
  Inspector as a property grid: the component chosen, Properties and Events with a search box, check boxes, drop-downs,
  "..." for lists, in-place editing), `editor.c` (one tab a unit: its code and its form with "Form1.c | Design" at the
  bottom, F12), the designer's form as a window (icon, caption, its glyphs), a dotted grid and hollow blue grips; an icon
  tool bar with Windows 64-bit and Debug/Release (Debug: `-O0 -g`); the Messages pane shown when building; C++Builder's
  menus and keys (F9, Ctrl+F9, Shift+F9, F11, F12, Alt+F12, Alt+Up Find Declaration, Alt+G, Ctrl+Space). Refactor,
  Component and Tools menus come with their commands. Test `ui`.
- **B6** done 2026-12-03 (branch `b6`): `src\dap.c` (DAP over lldb-dap), `debug.c` (F9 debugs: breakpoints by F5 or the
  gutter, the execution point, Step Over/Trace Into/Run Until Return, Pause, Reset; the Debug pane with Local
  Variables as a tree, Call Stack and Breakpoints; the program's output in the Messages). Needs TCodeEdit's margin
  click (`codeedit` 551b8c1). Tests: debug, debug-pause, debug-keys. Not yet: watches, conditions on breakpoints,
  Run to Cursor (F4), evaluating on hover, breakpoints kept between sessions.
- **B7a** C++ done 2026-12-03 (branch `b7`), on AESXCL's A4 (`aesxcl.hpp`, `vcl.h`, `aesxcl-c++`): File > New > Forms
  Application - C++ makes C++Builder's files (`Project1.cpp` with `USEFORM` and `Application->CreateForm`, `Unit1.cpp`
  whose constructor calls `LoadForm(this, "Unit1.xfm")`, `Unit1.h`, `Unit1.xfm`). `src\cppunit.c` keeps the header's
  `__published:` section (a field a component, the handlers' declarations, each event's C++Builder parameters) and its
  `AX_PUBLISHED(TForm1, ...)` list in step with the form, when it is saved and when a handler is named; the stubs are
  `void __fastcall TForm1::Button1Click(TObject *Sender)` in `Unit1.cpp`. A C++ unit's page has three parts
  (`Unit1.cpp | Unit1.h | Design`); the Projects tree shows the header and form under the unit; a new form in a C++
  project gets its unit and a line in the main file. A project is C++ when a `.cpp` is among its files: it builds with
  `aesxcl-c++` (no gen step: the forms are read at run time), clangd gets `clang++ -std=c++17 -fdeclspec`. The
  debugger joins a program's output into whole lines. Tests: cpp-project, cpp-header, cpp-run, cpp-stubs(-files),
  cpp-intel, cpp-debug.
- **B7b** Basic done 2026-12-03 (branch `b7`), on gxBasic's `.xfm` forms (AES-X a3 74af400; the user decided
  2026-12-03 that gxBasic and gxPascal read `.xfm`, `.nform` dropped): File > New > Forms Application - Basic makes
  `Form1.frm` (VB6's code: `Attribute VB_Name`, `Option Explicit`, `Button1_Click`) beside `Form1.xfm`; the first form
  starts the program. `src\basunit.c`: the designer names handlers VB6's way (`Button1_Click`, `Form_Load` for the
  form's OnCreate, `opt_Click(Index As Integer)` for a control array's `opt_1` with `Index`; KeyPress's `KeyAscii As
  Integer`, MouseDown's VB6 parameters) through the designer's new namer hook, and writes the Subs in the `.frm`. A
  project is Basic when a `.frm` or `.bas` is among its files: built by `gen\build-basic.cmd` (gxbasic into
  `gen\basic`, then clang with gx's run time and AESXCL; until the SDK has `gxbasic.cmd` (A5e) the tools are the AES
  Everywhere tree's `spike\out\lang`, `spike\out\gx` and `lang\src` beside the SDK). The debugger works on `.frm` lines
  through gxbasic's `#line`s (locals by their Basic names). Tests: basic-project, basic-run, basic-stubs(-file),
  basic-debug. Clangd-like help for Basic and Pascal: B12 (AES-X's gxlsp), VB6's `.frm` header written.
- **B7c** Pascal done 2026-12-03 (branch `b7`), on gxPascal's `.xfm` forms (AES-X a3 829d9e4): File > New >
  Forms Application - Pascal makes Delphi's files (`Project1.dpr` with `uses Unit1 in 'Unit1.pas' {Form1}`,
  `Application.CreateForm`, `Run`; `Unit1.pas` with `{$R *.xfm}`; `Unit1.xfm`). `src\pasunit.c` keeps the form
  class's first (published) part (a field a component, the handlers' declarations with Delphi's parameters: `var
  Key: Char`, `TShiftState`, `TMouseButton`...) and the interface's `uses` (each component class's unit: StdCtrls,
  ExtCtrls, ComCtrls, Buttons, Grids, Menus, Dialogs...) in step with the form, when it is saved or a handler is
  named; stubs are `procedure TForm1.Button1Click(Sender: TObject);` before the unit's `end.`, the caret in the body;
  a new form in a Pascal project gets its unit and its lines in the program. A project is Pascal when a `.dpr` or
  `.pas` is among its files: built by `gen\build-pascal.cmd` (gxpascal on the `.dpr` into `gen\pascal`, then clang
  with libgxpgui, libnprt and AESXCL; tools as Basic's until A5e). The debugger works on `.pas` lines (gxpascal's
  `#line`s; `Self`, `Sender` and the locals). Tests: pascal-project, pascal-unit, pascal-run, pascal-stubs(-file),
  pascal-debug, pascal-arrays (a control array: one field `opt: array[0..1] of TRadioButton`, its elements' shared `optClick`; gxPascal binds `opt_k` with `Index = k` to `opt[k]`). Not yet: code help for Pascal.
- **A5e wrappers** (2026-12-03, AES-X a3 00af512): Basic and Pascal projects build with the SDK's `bin\gxbasic.cmd` and `bin\gxpascal.cmd` (`-g` for Debug, `-windows`/`-console`, `-gen gen\basic` or `gen\pascal`, `-o`); the generated build scripts and the AES-X tree's paths are gone. **Known:** lldb-dap now and then loses a Step Over across a C++ form's `LoadForm` call (the program goes on, no stop comes; lldb's command line steps over it 10 times in 10); Pause or F9 recovers. `cpp-debug` steps over plain statements.
- **B8** done 2026-12-03 (branch `b8`): `tools\make-dist.ps1` makes the bundle (`D:\claudelocal\dist\AESBuilder`, 403 MB, 5,473 files; `-Zip` also a zip): `AESBuilder.exe` and `fonts\`, `sdk\` (the AESXCL SDK: C, C++, gxBasic, gxPascal; its wrappers' default llvm-mingw rewritten to the bundle's `%~dp0..\..\llvm`), `llvm\` (llvm-mingw for x64 Windows only, mirrored without the arm64, armv7, arm64ec and i686 targets, busybox, python, the Linux compiler-rt and the tools AESBuilder never runs: 715 MB to about 370), `README.txt`. AESBuilder finds `sdk\` and `llvm\` beside itself and gives what it starts `AESXCL_LLVM` (its first trace line says which it uses). `tests\dist.ps1`: with PATH only Windows's folders and no `AESXCL_*`, the bundle names no folder of the machine it was made on, uses its own SDK and llvm, and passes all of `test.ps1` (`test.ps1 -Exe`). Not yet: a run on a second PC; an installer or a signed zip.
- **A6 properties** (2026-12-03, branch `a6`, on AESXCL A6b/A6c, a3 c368b99): the designer and the Object Inspector have Color, Font.Color, Font.Height, Font.Name, Font.Size, Font.Style, ParentColor and ParentFont on every control and the form, TextHint on edits, combo boxes and memos, WordWrap on labels, Alignment on edits. They are `member` properties (dclass.h): set by name through AESXCL's `ax_member_set` on the designer's controls (the form's on its surface) and in a C form's generated code; a colour is a `cl` name or `$00BBGGRR` (an editable drop-down; anything else refused); an own Font writes `ParentFont = False`, and ParentFont = True drops the Font.* lines, as Delphi does. Test designer-fonts. AESXCL's depth fix (c368b99) brings a container's children into the designer. A form's own Color shows since AESXCL bb87115 (clInfoBk had no AESXCL name); the crash seen once after Alt+F12 was likely a paint box freed in its own paint, fixed in the same commit.
- **Pause while starting** (2026-12-09, branch `a6`, on the new PC): lldb-dap refuses `pause` ("Process is not running.") until the launch is configured, and starting a program took over 4 s there, so `debug-pause` failed now and then and a Pause soon after Run did nothing. `debug.c` holds such a Pause until `configurationDone` is answered and asks again (up to 10 times, ~200 ms apart) when one is refused while running. Test debug-pause-early (Pause right after the build). All 50 tests pass.

## B9: cross-compiling (planned 2026-12-09)

The user, 2026-12-09: "make AESBuilder for windows with cross compiling support for GemX, Linux and BSD, macOS and
the web. For x64, x32, arm32, arm64 for every platform", and "At the end we will make a zip that contains
everything, program, compilers etc. If I unzip it in a folder I can run AESBuilder with no path problems, compile
and cross-compile for all targets". AESBuilder itself stays a Windows x64 program (in B9: B10 makes it a GemX program too).

**Decisions (the user, 2026-12-09):**
- AESXCL for each platform and CPU (its libraries, and gxBasic's and gxPascal's run times) is **AES-X's work**, done by
  the AES-X session; AESBuilder adds the targets, the toolchains, the sysroots, Run on the target and the zip, and takes
  each platform as AES-X delivers it.
- Linux and FreeBSD sysroots come from **the distributions' own packages**, downloaded and unpacked on Windows (each
  download listed with its name and size for the user's yes first).
- **macOS later**, after AES-X's A9 (a Cocoa shell); then x64 and arm64 only.
- **Build, then Run on the target over SSH**; debugging on the target later (Windows keeps its debugger).

**The targets.** One clang (llvm-mingw's 23.1.4: x86, ARM and AArch64 for every system, `ld.lld`) for all but the web,
which is Emscripten's.

| Platform | x64 | x32 | arm64 | arm32 | AESXCL today |
|----------|-----|-----|-------|-------|--------------|
| Windows (as now) | `x86_64-w64-mingw32` | -- | -- | -- | done |
| GemX | `x86_64-linux-musl` | `i686-linux-musl` | `aarch64-linux-musl` | `armv6kz-linux-musleabihf` (Pi 1 up) | x64 (`aesxcl-gemx`); the others need AES-X; GemX's i686 sysroot needs GemX's X19 |
| Linux (Debian 12, glibc 2.36 and up) | `x86_64-linux-gnu` | `i686-linux-gnu` | `aarch64-linux-gnu` | `armv7-linux-gnueabihf` | A8 L1 (in a VM, gcc); per-CPU builds need AES-X |
| FreeBSD 14 | `x86_64-unknown-freebsd14` | `i686-unknown-freebsd14` | `aarch64-unknown-freebsd14` | `armv7-unknown-freebsd14-gnueabihf` | A8 L6, not started |
| Web | one target, `wasm32-unknown-emscripten`: the browser runs it on any CPU | | | | done (A10) |
| macOS (later) | `x86_64-apple-macos11` | none (no 32-bit since 2019) | `arm64-apple-macos11` | none | A9, not started |

FreeBSD 15 has no 32-bit x86 any more, so FreeBSD 14 is the base for all four (its programs run on 15); to check
when the sysroots are fetched. Windows's other CPUs (x86, arm64) would cost little with llvm-mingw but were not asked for.

**Steps.**

| Step | What | Done when |
|------|------|-----------|
| B9a | **Targets in a project.** `.axproj` lines `target = gemx-x64` ... and `active = ...`; the Projects tree's Target Platforms node (add, remove, activate, as C++Builder's); the tool bar's platform list; outputs in `<platform>\<cpu>\<Debug or Release>\` (C++Builder's `Win64\Debug`); Build builds the active target, Project > Build All Platforms each. | a project has several targets and builds the one chosen |
| B9b | **Toolchains.** `targets\<platform>-<cpu>.ini` beside `aesbuilder.exe` (triple, compiler, sysroot, AESXCL's folder, flags, the program's form: `.exe`, GemX's `.PRG` or `.axf` bundle, an ELF, a web page); a target whose parts are missing shows "not installed" and what is missing. Every path relative to AESBuilder's folder. First with what exists: Windows x64, GemX x64, the web. | a forms program in C, C++, Basic and Pascal builds for GemX x64 and as a web page from AESBuilder |
| B9c | **Sysroots.** `tools\sysroot.py`: Debian 12's packages for amd64, i386, arm64, armhf (glibc, cairo, freetype, fribidi, fontconfig, X11, Xext and what they need, resolved from Debian's `Packages` lists, checked by sha256) and FreeBSD 14's `base.txz` and `pkg` packages for the four CPUs, unpacked into `sysroots\<platform>-<cpu>`; links made relative. | a plain C program and a cairo + X11 one link for all eight |
| B9d | **Code help per target.** clangd gets the active target's triple and sysroot (its errors are the target's); gxPascal's `{$IFDEF}` symbols per target (`LINUX`, `FREEBSD`, `GEMX`, `CPUARM`, `CPU32` ...). | switching the target changes what clangd reports |
| B9e | **Each platform as AES-X delivers it**: GemX x32, arm64, arm32; Linux's four; FreeBSD's four; the generated code and the build per target checked by tests (the program's ELF machine and loader read back). | every target in the table builds the test forms program |
| B9f | **Run on the target.** Connection profiles (host, port, user, key, remote folder), one a target; Run copies the program with its fonts and language packs over SSH (Windows's OpenSSH `scp`, `ssh`), starts it there, its output in the Messages; Program Reset ends it. Machines: the Debian 12 VM (x64) and VMs for the others (QEMU; Debian's i386, arm64, armhf; FreeBSD), GemX in QEMU (`gxrun`), real ones where the user has them (Pi, Mac mini). The web: a local server and the browser. | the test program runs on each target that has a machine |
| B9g | **The all-targets zip.** `tools\make-dist.ps1 -Targets all -Zip`: AESBuilder, the SDK with every target's AESXCL, llvm-mingw (no target trimmed that a target needs), Emscripten with its own Node and Python, every sysroot, the target files, OpenSSH's tools if Windows lacks them; no path of the machine it was made on anywhere (the scripts find their folders from where they are). `tests\dist.ps1 -Targets all`: unzipped into a fresh folder whose path has spaces, PATH only Windows's, no `AESXCL_*` or `EMSDK`: `test.ps1` passes and every target builds. | the zip works from any folder on a PC with nothing installed |
| B9h | **macOS** (after A9): x64 and arm64, built on the user's Mac (Apple's SDK is licensed for Apple hardware only). | -- |
| B9i | **NetBSD** (added 2026-12-10: AES-X supports it, its A8 L8; **done 2026-12-11**): NetBSD 11.1 for x64, x32, arm64, arm32 -- `targets\netbsd-*.ini` over the sysroots AES-X's L8b makes in `D:\claudelocal\sysroots\netbsd-*` (NetBSD's sets and pkgsrc's packages, AESBuilder's layout) and its AESXCL for each (`aesxcl-sdk\targets\netbsd-*`); LLVM's NetBSD triples; gxPascal's names (`NETBSD BSD UNIX POSIX` and the CPU's); `stage-targets.ps1`, `make-dist.ps1 -Targets all`, the tests' ELF table (NetBSD's loader `/libexec/ld.elf_so`, as LLVM writes it); Run over SSH as FreeBSD's. | every NetBSD target builds the console and forms test programs; the zip has them |
| B9j | **Windows x86 and arm64** (added and **done 2026-12-12**; AES-X's SDKs from `spike\build.ps1 -Arch x86\|arm64`): `targets\windows-x86.ini`, `windows-arm64.ini`, kind `pe` -- llvm-mingw's clang for i686- and aarch64-w64-mingw32 (its own sysroots), the SDK's AESXCL, static; `make-dist.ps1` keeps llvm-mingw's x86 and arm64 parts. x86 runs on this PC (`runhere = 1`, WOW64), Debug without the debugger (llvm-mingw's LLDB is 64-bit: it stops in WOW64's code); arm64 runs on an arm64 Windows machine over SSH (B10e's Windows Run). Basic and Pascal for them wait for the SDKs' gx run times | a C and a C++ forms project build for each (the PE's machine read back), x86's runs here |
| B9k | **RISC-V** (asked 2026-12-12 with B9j; AES-X's A12 kits): `targets\linux-riscv64.ini` (Debian 13), `linux-riscv32.ini` (Buildroot 2026.11's glibc: no distribution has one), `freebsd-riscv64.ini` (FreeBSD 14.5, its GUI libraries AES-X's cross-built), `netbsd-riscv64.ini`, `netbsd-riscv32.ini` (NetBSD 11.1), kind `elf`, AES-X's AESXCL and gx run times for each. Their compiler is `${llvmall}`: `llvm-all\` beside AESBuilder, LLVM 23 with RISCV (llvm-mingw has none; `stage-targets.ps1` makes it a junction, the bundle has only its clang, ld.lld and `lib\clang`); clang.exe is C++ too by `--driver-mode=g++`. On GemX `${llvmall}` is GemX's own clang. Run checked 2026-12-12 on AES-X's NetBSD riscv64 VM (QEMU, emulated; a .remote with display = :7 for its Xvfb and guirun = env LD_LIBRARY_PATH=... for the cairo and fribidi sent there, as it has no pkgsrc): a C console program (NetBSD riscv, 1.414214, exit 3), a forms program (its form and Greek text shown, closed by its timer), Basic's and Pascal's console programs; the same on AES-X's Linux riscv32 VM (Buildroot's, its own cairo: display = :7 only). The others' VMs not yet (Linux riscv64's key, FreeBSD's X, NetBSD riscv32's kernel). GemX's editions: `gemx\targets\*-riscv*.ini` (`tools\gemx-ini.py`) and `gemx\targets\web.ini` (by hand: `/bin/sh ${here}/bin/aesxcl-web`, AES-X's web kit on GemX's clang, wasm-ld and binaryen, GemX's devkit-riscv 00c3f2f; no -f preloads there), staged by `stage-gemx-kits.ps1`; checked on GemX when its disks build again (after X26). A project now keeps up to 32 platforms (was 16: 24 targets beside Windows 64-bit), the CPU list orders x86 and RISC-V after the others. **Done 2026-12-12** (netbsd-riscv32's Basic and Pascal: AES-X's gxrt and nprt bring libatomic's 64-bit atomics, which RV32 NetBSD's libc has not) | the B9 and B11 cross cases (console C and C++, forms C and C++, Basic and Pascal console and forms) for the five, the ELF's CPU (EM_RISCV, its class) and loader read back; `platforms-many` (every target on one project) |
| B9l | **Atari TOS** (asked 2026-12-12: native only, no GemX edition; AES-X's A12 kit): `targets\tos-m68k.ini`, kind `tos`: FreeMiNT's GCC 13.5 for m68k-atari-mintelf (`m68k-mint\`, Windows-hosted, MiNTLib, fdlibm, gemlib; -m68020-60), AESXCL for TOS (`include\aesxcl`, `lib\libaesxcl.a` with -lgem); its linker writes the TOS program: a GEM one's .PRG, a console one's .TOS (new key `consolesuffix`). GCC wants `nocolor = -fdiagnostics-color=never` (new key; clang's -fno-color-diagnostics the default). C only: AESXCL's C++ needs clang's __declspec(property), so `cxx` is empty and a C++ project is refused. Basic and Pascal: AES-X's gx run times for TOS (`lib\gx.txt`): gxflags with `-include gxtls.h` (cooperative green threads, nanosleep and usleep wrapped) and one link group (gxlibs ends it); every Basic or Pascal program a GEM .PRG (new key `gxsuffix`). Run (new key `runlocal`, run.c's run_local): `targets\tos-run.py` runs the program on an Atari TT in Hatari 2.6.0 (68030, 68882, EmuTOS 1.4, FreeMiNT 1.19, XaAES) by AES-X's tos\hatari\run.py: the program on D:, AUTORUN.PRG runs it and ends Hatari; its output and exit code come back to the Messages; Hatari's window shown. The TT's disk (`tt\`, about 330 MB) is made by the first Run, never bundled. **Done 2026-12-12** | `tos-console`, `tos-forms` (0x601A read back), `tos-error` (GCC's error at its line), `tos-cpp` (refused), `tos-bas`, `tos-pas`, `tos-fbas`, `tos-fpas` (Basic and Pascal, console and forms), `tos-run` (a console program's output and exit code 3, a forms program's form and Greek text, in Hatari), `tos-run-gx` (Basic's and Pascal's output in Hatari) |
| B12 | **Code help for Pascal and Basic** (asked 2026-12-12; the user chose: all four of clangd's -- errors as typed, completion, parameter hints, Alt+Up's definition -- for both, completion written as declared, the forms' .xfm read for their components). AES-X's `sdk\bin\gxlsp(.exe)` (its `lang/tools/gxlsp`, on gxBasic's and gxPascal's own checker) is the server; `intel.c` the client: a Pascal or Basic project starts `gxlsp --pascal` (the .dpr, gxpascal's -I and -F) or `--basic` (the .frm, .bas and .cls in build order), its .xfm files, `-T NAME` for another platform; languageId `pascal` or `vb`; '.' completes, '(' and ',' the hint; the comments and strings of Lexilla's pascal and vb lexers skipped; restarted when files are added or removed, or the platform changes. **Done 2026-12-12** with AES-X's gxlsp (Pascal: the .dpr only, its units find their forms; Basic: the .xfm given too; gxlsp publishes every open file's diagnostics, empty when clean, as clangd) | `pas-intel`, `bas-intel`: a clean file's 0 errors, `Caption` completed, an error as typed, Find Declaration (Pascal's field, Basic's component in the .xfm); skipped when the SDK has no gxlsp (`pas-intel-nolsp`) |

**Progress.**
- **B9a, B9b** (2026-12-09, branch `b9`): `src\target.c` reads `targets\*.ini` (beside `aesbuilder.exe`; `AESB_TARGETS`
  another folder) and expands `${here}`, `${llvm}`, `${sdk}`, `${python}` and the file's own keys, so no path of a
  machine is in them; `needs =` lists what must be there, else the target is "not installed" (the planned ones have no
  `needs` yet). `.axproj` has `target =` and `active =` lines; the tool bar's list chooses (`platform:NAME` in the
  tests' steps), the Projects tree lists them under Target Platforms, Project > Build All Platforms builds each in turn.
  Windows 64-bit builds as before (its output in the project's folder); another target's program goes to
  `<project>\<target>\<Debug|Release>\` (GemX's `Hello.PRG`, the web's `index.html`). `targets\gemx-x64.ini`: clang with
  GemX's sysroot and loader, AESXCL's `libaesxcl.so` over GemX's `libaes`, `libvdi`, `libtos` (C and C++);
  `targets\web.ini`: AES-X's `web\aesxcl-cc.py` (C; its options before the sources). Basic and Pascal say they are
  Windows's alone until AES-X has their run times for the target. `tools\stage-targets.ps1` fills `out\targets\NAME\`
  for working here (headers and libraries copied, sysroot, AES-X and Emscripten as junctions). The forms' generated
  headers include `<stddef.h>` (GemX's `aesxcl.h` does not bring `NULL`). `AESB_TRACE_CMD` traces each command and
  message. Tests: platforms, platforms-file, platforms-all, gemx-elf, gemx-cpp(-elf), gemx-basic, web, web-page
  (skipped when `out\targets` has no such folder); all 59 pass.
  **Known:** the full suite's form-text ended once with AESBuilder gone right after Alt+F12 showed a form as text
  (no trace after `view: Form1.xfm as text`); alone it passed 14 times in 14. It looks like A6's crash seen once after
  Alt+F12 (2026-12-03), which was thought fixed in AESXCL bb87115: AES-X's to look at if it comes again.
  Not yet: Run on the target (B9f); clangd per target (B9d); the web build's objects go into AES-X's output folder
  (`top\out\obj\page_NAME`, its `aesxcl-cc.py` has no option for another).

- **B9c's downloads listed** (2026-12-09, nothing fetched): `doc/b9c-downloads.md`, each file's URL and size in
  `tools/sysroots.tsv`. Debian 12 (28 packages a CPU, 57.7 MB for all four), FreeBSD 14.5's base packages (6 a CPU,
  114.4 MB), FreeBSD's ports index (35.2 MB) for its GUI libraries' names. **Downloaded** (the user's yes,
  2026-12-09) and unpacked into `D:\claudelocal\sysroots\<target>` by `tools\unpack-sysroot.py`; C and C++ build
  against all eight. FreeBSD's GUI packages (92 files, 79.6 MB) listed from the index,
  downloaded (the user's yes) and unpacked: cairo links for all four FreeBSD CPUs. B9c done.
- **B9e, the toolchain half** (2026-12-10; the user asked for it as "B9d", which in this table is code help):
  `targets\linux-{x64,x32,arm64,arm32}.ini` and `targets\freebsd-{...}.ini` over B9c's sysroots (staged as
  junctions by `tools\stage-targets.ps1 -Sysroots`); a console program (the project's `gui = 0`) in C or C++
  builds for all eight from AESBuilder, its ELF's CPU and loader right (tests console-b9-c, console-b9-cpp and
  their -elf checks, which read PT_INTERP). The target files' new keys: `guicflags`, `guilibs` (added for a forms
  program only) and `guineeds` (AESXCL's files: missing, a forms program says "AESXCL is not there for X yet",
  test linux-forms); `needs` alone says installed or not. GemX x64's file split the same way. The other half:
  forms programs, once AES-X's AESXCL for each target is there (A8 L3 has it built in the Debian VM for x64).
  (2026-12-10: `D:\claudelocal\aesxcl-linux` and `aesxcl-freebsd` hold AES-X's staged sources only, no libraries:
  its builds stay in its VMs.)
- **B9d** (2026-12-10, the user away: "continue as planned with recommended options"): clangd reads the code as
  the project's active target's -- `compile_commands.json` from the target's `cc`/`cxx`, `cflags`, `cxxflags`
  (`-x c++`) and, for a forms program, `guicflags`; choosing another platform restarts clangd and gives it back
  the files open (`intel_retarget`). Test intel-target: one file, `#error` under `__linux__ && __aarch64__` and
  under `__FreeBSD__ && __i386__`: none on Windows, its own on Linux arm64 and FreeBSD x32. Not done: gxPascal's
  `{$IFDEF}` symbols per target (Basic and Pascal build for Windows alone yet).
- **B9f** (2026-12-10): `src\run.c`. A machine is `targets\NAME.remote` beside the target's file (this PC's own,
  never bundled): `host`, `user`, `port`, `key`, `dir` (from the remote home, default `aesbuilder`), `display`
  (`DISPLAY=` for an X11 program), `ssh`/`scp` (Windows's OpenSSH by default). Run (and Run Without Debugging)
  builds, then one `cmd.exe`: `ssh mkdir -p`, `scp` the program, `ssh -tt` `chmod +x` and run it; BatchMode (a
  key, never a password); its output in the Messages as it comes, "The program ended on X (exit code N)". Program
  Reset ends it: captured programs now start suspended in a job (`proc_kill` ends the job: cmd, ssh and what they
  started). No machine: a message naming the file to write. Run with the debugger on a target: a message, then
  it runs without one (remote debugging later, as the user chose). The web: Python's `http.server` on
  127.0.0.1:8765 (the target file's `port`) over the page's folder, the browser opened at it (not in the tests:
  `AESB_NO_BROWSER`); the server ends with AESBuilder. Tests: run-remote and run-remote-commands, run-reset,
  run-no-machine (stand-in ssh and scp: `.cmd` files that log what they are asked; no real machine was run on --
  no VM was started), web-run (the page fetched while AESBuilder serves it, gone after). GemX in QEMU (`gxrun`):
  not made (QEMU is GemX's and AES-X's to start). The program's fonts and language packs are not copied yet.
- **B9g, the script** (2026-12-10): `tools\make-dist.ps1 -Targets all [-Zip]`: the targets' files (never a
  `.remote`), the eight sysroots with only `lib`, `lib64`, `usr\include`, `usr\lib` (and FreeBSD's `usr\local`
  ones), GemX x64's AESXCL and its sysroot trimmed to the shared libraries AESXCL's need (DT_NEEDED followed from
  libaesxcl, libaes, libvdi, libtos, and the C and C++ run times: 22 of them; WebKit, FFmpeg, Mesa ... left out),
  the web's AES-X `web\` and `aesxcl\`, its libraries, sources, fonts and deps, Emscripten (its `.emscripten` uses
  `$CFGDIR`) and its Python as the bundle's `python\`; the zip by Windows's `tar` (Compress-Archive stops at 2 GB).
  The folder: 3,051 MB, 74,810 files (web 1,527 MB, mostly Emscripten's LLVM; FreeBSD 141-169 MB each; Linux
  57-86 MB; GemX 142 MB).
  **Emscripten's cache:** Emscripten keeps the folder it last ran from in `cache\sanity.txt` and, run from another
  one, erases its whole cache (libc and the rest) to build it again. The build tree's `out\targets\web\emsdk`
  junction did that to the shared `D:\claudelocal\emsdk` (its sanity.txt became the junction's path; put back to
  AES-X's `d:\claudelocal\emsdk\upstream\bin` on 2026-12-10, the cache's contents the same). Now the web target's
  `env` has `EM_FROZEN_CACHE=1`: the cache used as it is, never checked or erased (a web build through the
  junction: 22 s); the bundle carries no `sanity.txt`.
  **The zip** (`-Zip`, Windows's tar): 1,099 MB (the folder 3,055 MB, 74,992 files); 13 to 20 minutes to make, 2.5
  to unzip. `tests\dist.ps1` on it unzipped into `D:\claudelocal\dist\unzip test 2\AES Builder` (spaces; PATH only
  Windows's; no AESXCL_SDK, AESXCL_LLVM, EMSDK): the whole of test.ps1 passed there -- every target's build, the
  web page built with the bundle's Emscripten and Python and served.
  **debug-keys is unsteady** (2026-12-10): in the build tree's last full run it alone failed (69 of 70), then lost
  its F8 in 2 of 3 runs on its own and in none of 4 with `AESB_TRACE_TIME` (the stop at 5-6 s, the F8 at 13 s: not
  late). `nkey:` goes to `GetFocus()`'s window, else the last child focused: the debugged program's console taking
  the foreground can send it elsewhere. Not B9's: the debugger starts lldb-dap by `proc_start_io` (unchanged); the
  job object is only for captured programs. Then made steady (the same day, the user's "do them"): six more runs
  stepped, three of them with Notepad in front before the F8 (so not the focus either); the case now presses F8
  twice, 6 s apart -- a first one lost (Step Over still off) leaves the second to step from 11 to 12, else the
  second steps on to 13 (the expected lines are all still there).
- **B9d, Pascal** (2026-12-10, the user: "do them"): a target file's `pascal` holds gxPascal's `{$IFDEF}` names for
  it (as AES-X's `lang\src\gxpascal\files.c` has them, plus FreeBSD's -- `FREEBSD BSD UNIX POSIX` -- and GemX's
  other CPUs, which its table lacks). gxPascal's run time is Windows's alone, so a Pascal project built for
  another target is read as that target's: `gxpascal.exe -T x64`, Windows 64-bit's names undefined (`-U`), the
  target's defined (`-D`), its C in `NAME\Debug\gen`; its errors at their `.pas`/`.dpr` lines; with none, "No
  program yet: gxPascal's run time for X is AES-X's to make" (trace `build: Pascal checked for NAME`). Test
  pascal-target: Linux x64 checked; Linux arm64 and FreeBSD x32 each stop at their own unknown name; Windows builds.
- **B9f, GemX in QEMU** (2026-12-10, the user's go-ahead to start QEMU): `targets\gemx-vm.py` boots a GemX disk
  (GemX's base0: `out\base0\disk.img`) with QEMU's `snapshot=on` -- the disk only read, the machine's writes thrown
  away -- its SSH at 127.0.0.1:2240 (GemX's own gates use 2231 and 2232), its firmware variables, serial log and
  pid in `vm\` beside the script, nothing in GemX's folders; a GTK window shows GEM's screen (SDL stalled the
  kernel at its virtio input here; `--headless`, `GEMX_VM_HEADLESS=1`: none). The machine file's new keys (any
  target's): `vm` (run before the copy: starts the machine unless it answers), `vmstop` (as AESBuilder ends),
  `options` (more `-o`s: the VM's host key not kept), `guirun` (a forms program under it: `GEM.PRG /X`, GEM for
  that program alone, ended with it -- base0 has GEM off, the display the gate person's).
  `targets\gemx-x64.remote.example` is the file to copy (disk and key paths to set). QEMU leaves Run's job
  (`CREATE_BREAKAWAY_FROM_JOB`; the job allows it), so Program Reset ends the program, not the machine. scp's
  destination unquoted: Windows's scp speaks SFTP, which took `'dir/'` literally. A forms project with `gui = 0`
  (Windows's console subsystem) links AESXCL on the other targets too (`uses_aesxcl`: gui, or forms in it; code
  help the same). Script step `waitrun`. Test gemx-qemu (only where `out\targets\gemx-x64.remote` is): the
  machine up in 13-17 s, "hello from Linux x86_64" and exit code 3, then the forms test's program under GEM
  ("GEM: the AES's server ...", its form's caption and Greek text back, "GEM: ended", exit code 0), the machine
  stopped at the end (gemx-qemu-stopped).

- **B9e, forms programs on Linux and FreeBSD** (2026-12-10, once AES-X's A8 L7 made AESXCL for all eight with
  `linux\cross.py`): `tools\stage-targets.ps1` copies `D:\claudelocal\aesxcl-sdk\targets\NAME`'s `include\aesxcl`,
  `lib\libaesxcl.so` and `fonts\` into `out\targets\NAME` and makes `extra\` a junction to its
  `sysroot-extra\NAME` (what the sysroot lacks for AESXCL: Debian's GUI libraries -- cairo, X11, freetype, fribidi
  and theirs -- for Linux; C11 threads and FreeBSD 15.1's libc++ headers for FreeBSD, 7-13 MB each);
  `tools\make-dist.ps1 -Targets all` copies the same. The target files: `guilibs` adds `-Wl,-rpath,$ORIGIN` and
  `-rpath-link` to `extra\`'s libraries; `guineeds` also wants `fonts\NOTOSANS.TTF`; new key `guifiles`
  (`lib\libaesxcl.so; fonts`): after a forms build for an ELF target AESBuilder copies them beside the program
  (unchanged files kept), and for C++ the project's forms too (`LoadForm` reads them from the working folder);
  Run sends them with it (`scp -r`, the program first). FreeBSD's C++ (console too) is compiled against
  `extra\usr\include\c++\v1`, LLVM 19's libc++ headers, as AES-X's own: FreeBSD 15.1's `libc++.so.1` lacks
  symbols newer headers ask for (`needs` checks they are there). Tests forms-b9-forms and forms-b9-forms-cpp: a C
  and a C++Builder forms project built for all eight, each ELF's CPU and loader, `libaesxcl.so` needed with
  `$ORIGIN`, the library, fonts and (C++) the form beside it; run-remote-forms-commands: scp sends them. Not
  done: running them on real Linux and FreeBSD machines (AES-X's own tests ran its programs there, the same way:
  the library beside the program, `fonts\` in its working folder); linux-forms (no AESXCL: said so) runs only where
  AESXCL is not staged.
- **B9i, NetBSD** (2026-12-11, the user: "add the NetBSD targets to AESBuilder", once AES-X's A8 L8 had made the
  sysroots and AESXCL for all four).  NetBSD 11.1, not the planned 10.1: AES-X's L8 is built and tested on 11.1.
  - `targets\netbsd-x64.ini`, `netbsd-x32.ini`, `netbsd-arm64.ini`, `netbsd-arm32.ini`: LLVM's NetBSD triples
    (`*-unknown-netbsd11.1`, arm32's `-eabihf`) over `D:\claudelocal\sysroots\netbsd-*` (AES-X's `linux\netbsd-sysroot.py`: NetBSD's sets with
    pkgsrc's cairo and fribidi in `usr\pkg`, X in `usr\X11R7`).  C++ is GCC's libstdc++ (`-stdlib=libstdc++`,
    `-lgcc_s` for its unwinder).  `guilibs` links against `usr\pkg\lib` and `usr\X11R7\lib` (`-rpath-link`).  At run time
    `libaesxcl.so` finds them itself, by its own rpath.  There is no `extra\`: the sysroot lacks nothing.
  - Two CPU fixes, as AES-X's.  x32 gets `-mstack-alignment=16`: a 64-bit NetBSD's 32-bit libc uses SSE and needs it.
    arm32 links with `-Wl,-m,armelf_linux_eabi`: lld lacks the emulation clang names for NetBSD.
  - gxPascal's names are `NETBSD BSD UNIX POSIX` and the CPU's.
  - `tools\stage-targets.ps1` and `make-dist.ps1 -Targets all` take the four as well.  The dist keeps the sysroot's
    `lib`, `usr\include`, `usr\lib`, and `usr\pkg`'s and `usr\X11R7`'s `include` and `lib`.
  - The tests' ELF table adds NetBSD's loader `/libexec/ld.elf_so`, which is what LLVM writes.  So console-b9-c,
    console-b9-cpp and both forms cases now build for twelve targets.
  - Run on NetBSD VMs (AES-X's, `D:\98.VMs\Qemu\x64\NetBSD` and `Aarch64\NetBSD`).  For each CPU, AESBuilder's
    builds of a C and a C++ console program, and of a new C and a new C++Builder forms project, ran: the console
    programs printed their answers, and the forms programs showed their form under Xvfb and ended, exit 0.  That
    is all 16.  The 32-bit and arm64 runs used the sysroot's GUI libraries, as AES-X's `test.py` sends them.
  - Run (B9f) needs nothing new: a `targets\netbsd-*.remote` names the machine, as FreeBSD's do.

**macOS through fpcupdeluxe's packages (evaluated 2026-12-09, the user asked; nothing downloaded).** For a Windows
host fpcupdeluxe fetches `Darwin_All_Clang_16.zip` (release `windows_crossbins_all`, 69 MB: Apple's ld64 ported to
Windows with libtapi, clang 16, `dsymutil`, `strip`; no `lipo`, `ar`, `install_name_tool`, `codesign`) and
`Darwin_All_OSXQuartz_1203.zip` (release `crosslibs_all`, 117 MB, 459 MB unpacked: trimmed MacOSX 10.13, 11.0 and 12.3
SDKs and XQuartz's cairo, fontconfig, freetype). The SDKs keep `usr\include` whole, `crt1.o`, libSystem, libc++ (headers
only in 12.3), and every framework as `.tbd` stubs, but **the frameworks' headers are removed** (AppKit, Foundation,
CoreGraphics, CoreText have none: FPC brings its own Pascal declarations). So: plain C and C++ for x64 and arm64 should
link with our clang 23 and lld (`ld.lld -flavor darwin`; untried); a Cocoa shell (AES-X's A9) cannot be compiled from
them alone; i386 needs the 10.13 SDK and their ld64 (lld has no i386 Mach-O), and runs only up to macOS 10.14. Apple's
Xcode and SDKs Agreement (EA2002) allows the SDK only "on Apple-branded computers" and forbids redistributing it;
fpcupdeluxe's pages say nothing about that. Bundling these in AESBuilder's zip would redistribute Apple's SDK.
**The user, 2026-12-09: "Leave cross compiling MacOS for now"** -- no macOS target in B9 until the user takes it up
again (then B9h, or these packages, as the user decides).

**Size.** B8's zip is about 400 MB. Emscripten adds about 1 GB, and each sysroot 100 to 300 MB, so the zip may come
to 3 to 4 GB. Trimming the sysroots (no docs, no static libraries we never link) is part of B9g.

The Object Inspector wants a grid and the Structure view a tree view: AESXCL's A3c brings
`TStringGrid`, `TValueListEditor` and `TTreeView`. Until then B3 uses list boxes and edit fields.

## B10: AESBuilder on GemX (planned 2026-12-10)

The user, 2026-12-10: "After AESBuilder for Windows is done (with all cross compilers) make AESBuilder for GemX with
the same configuration. All the build tools and compilers go to the default developer folder and AESBuilder as app
goes to \Applications." It starts when B9 is done (B9e's GemX CPUs and B9i, NetBSD, wait for GemX and AES-X).

**What GemX has (read 2026-12-10, GemX's `doc\reference\08-the-file-system.md`, `doc\developer\`, `tools\devkit.py`).**
`/System` is the sealed system (read-only, dm-verity; ext4 with case folding, but `/System/include` keeps exact
names); its tools come with the **Developer component** (`tools\devkit.py`, the `dev0` disk): clang 23.1.4, lld, the
LLVM tools, make, `aesxcl-cc`/`aesxcl-c++` in `/System/bin`, the SDK's headers in `/System/include` and
`/System/GEM/include`, `libaesxcl.so` in `/System/GEM/lib`; built for x86-64, arm64 and arm32. The component is part
of the system image: nothing is installed into `/System` afterwards. `/Applications` holds `.axf` bundles only
(`NAME.prg`, `NAME.inf`, `RESOURCE/`, `lang/`; installed signed, by `appinst`); a bundle with a `rights` line runs
in a sandbox that forbids `ptrace`. `~/Developer` (and `~/Developer/Exact`, exact names) is each person's folder for
their own programs. GemX has ssh and scp, pseudo-terminals and `posix_spawn`; it has no clangd, lldb, lldb-dap,
Python, Node or QEMU. So "the default developer folder" is the Developer component, which GemX builds.

**Where each part goes** (the `/System` parts are GemX's to add, in `tools\devkit.py`; AESBuilder makes what goes in
them):

| Folder | What | Made by |
|--------|------|---------|
| `/Applications/AESBuilder.axf` | `AESBuilder.prg`, `AESBuilder.inf` (no `rights`: its debugger traces programs), `RESOURCE/` (its icon), `lang/` (its strings), the New Project templates | AESBuilder (a signed bundle, installed by `appinst`) |
| `/System/bin` | there now: `clang`, `clang++`, `ld.lld`, the LLVM tools, `make`, `aesxcl-cc`, `aesxcl-c++`, `ssh`, `scp`. New: `clangd`, `lldb`, `lldb-dap`; lld's `lld-link` (Windows) and `wasm-ld` (the web); `gxpascal`, `gxbasic` (AES-X's, built for GemX) | GemX (LLVM with `clang;clang-tools-extra;lld;lldb` and every target: X86, AArch64, ARM, WebAssembly); AES-X (gx compilers) |
| `/System/lib` | `liblldb.so`; clang's own folder `/System/lib/clang/23` with compiler-rt's builtins for every target (Linux, FreeBSD, NetBSD, Windows, the web) | GemX |
| `/System/include`, `/System/GEM/include`, `/System/GEM/lib` | GemX's SDK and AESXCL for GemX itself: there now (`axcode.h` with A6g) | GemX |
| `/System/share/aesxcl/targets/NAME.ini` | AESBuilder's target files, GemX's edition (`/` paths, no `.exe`; `${here}` is the kit's folder) | AESBuilder |
| `/System/share/aesxcl/targets/NAME/` (exact names: sysroots have names that differ only in case) | the cross kits, as the Windows zip's `targets\NAME\`: `linux-*`, `freebsd-*`, `netbsd-*` (`sysroot/`, `include/aesxcl`, `lib/libaesxcl.so`, `fonts/`, `extra/`); `windows-x64` (mingw-w64's headers and libraries with libc++, from llvm-mingw's `x86_64-w64-mingw32`; AESXCL for Windows; gxBasic's and gxPascal's run times); `gemx-arm64`, `gemx-arm32` (GemX's sysroots, AESXCL for them); `web` (Emscripten, AES-X's web tools: after Python and Node) | AESBuilder's `tools\stage-targets.ps1` makes the tree; GemX copies it in |
| `/System/bin`, `/System/lib` | Python and Node, for Emscripten (later) | GemX |
| `~/Developer` | the person's projects (New Project's default) and their builds (`Hello/Debug`, `Hello/linux-x64/Release` ...); `~/Developer/Exact` for sources with names that differ only in case | the person |
| `~/Developer/Targets/NAME.remote` | the person's machines for Run (host, user, key), read after the system's `NAME.ini` | the person |
| `~/.ssh` | the keys Run uses | the person |

Size: the kits without the web come to about 1.5 GB (each Linux one 80-110 MB, each FreeBSD one 160-190 MB, NetBSD's
likely the same, Windows's about 200 MB); the web adds 1.5 GB. They make GemX's developer image that much bigger and
change only with a system update; if GemX wants them apart (installable kits on `/var`), that is GemX's decision.

**Steps.**

| Step | What | Done when |
|------|------|-----------|
| B10a | **AESBuilder portable.** `proc_posix.c` (pipes, `posix_spawn`, a process group in place of Windows's job), one path helper (`/` or `\`), commands as argument lists, not `cmd.exe` lines; `strcasecmp`; target files per host system; the tests' script steps run by a shell runner on GemX (its own key injector) | AESBuilder builds with GemX's `aesxcl-cc` for x86-64 and its script tests pass in the GemX VM (a `dev0` disk, the user's yes first) |
| B10b | **Done 2026-12-11** (see below). **The code editor on GemX** (AES-X's A6g): AX_CODEEDIT over GemX's Scintilla on AESXCL (Notepad's), with the completion list and call tips it lacks | AESBuilder's editor tests pass on GemX |
| B10c | **GemX's Developer component** (GemX's work): clangd, lldb, lldb-dap, every LLVM target, compiler-rt for each, gxPascal and gxBasic, the kits' folder | `clangd`, `lldb-dap` answer on GemX; clang links for each target |
| B10d | **Begun 2026-12-11** (see below: the bundle, installed; the debugger and code help wait for B10c). **AESBuilder.axf**: the bundle, signed, installed by `appinst`; the kits found in `/System/share/aesxcl/targets`; projects in `~/Developer`; Run on GemX itself (no QEMU), the debugger and code help as on Windows | in the GemX VM: a forms program designed, built, run, stopped at a breakpoint; completion works |
| B10e | **Begun 2026-12-11: the 13 kits and Run over SSH done; GemX's other CPUs wait for B10g** (see below). **Cross from GemX**: GemX's other CPUs, Linux, FreeBSD, NetBSD (four CPUs each), Windows x64; Run over SSH | every kit's test programs build on GemX, each ELF's or PE's CPU read back |
| B10f | **The web from GemX**, once GemX has Python and Node | the web test page builds on GemX |
| B10g | **AESBuilder for GemX arm64 and arm32**, once AESXCL is built for them (GemX has no x32 on x86-64: `IA32_EMULATION` off) | as B10d, on GemX's arm machines |

B9's "AESBuilder itself stays a Windows x64 program" holds for B9; B10 adds GemX as a host.

**B10a, done 2026-12-10.** One source tree for both hosts:
- **`src\port.h`:** the host's separator, the `.exe`/`.cmd` suffixes, the shell wrapper (`cmd.exe /d /s /c "..."` on
  Windows; none on POSIX, where `/bin/sh -c` runs each line), the home and New Project's folder (`~/Developer` on
  GemX), the native target (`gemx-x64`, `gemx-arm64`, `gemx-arm32` by the CPU), and the POSIX names of the CRT calls.
- **`src\proc_posix.c`:** fork and `/bin/sh -c` with a process group and a non-blocking pipe. Command lines stay
  strings, not argument lists: the target files and the SDK's wrappers are shell lines on both hosts.
- **The rest of the POSIX port:** the targets folder is read with `opendir`; `run.c` copies with POSIX calls, calls
  the system's `ssh`/`scp`, and opens links with `/System/GEM/libexec/openurl`.
- **On GemX the SDK and LLVM are `/System`.** A project made on Windows builds there: its `Hello.exe` becomes
  `Hello`. With no `lldb-dap`, Run in the Debug configuration runs without the debugger and says so.
- **The code editor is a stand-in until B10b** (`gemx\axc_none.c`: no editor control, as AESXCL's `axc_create`
  returning NULL means). AES-X's `ax_code.c` of the commit GemX's libaesxcl is (`tools\aesxcl.py`'s `COMMIT`) is
  compiled into AESBuilder, read with `git show`.

How it is built:
- `tools\build-gemx.ps1` cross-builds `out-gemx\AESBuilder.axf\AESBuilder.prg` on Windows, with llvm-mingw's clang,
  GemX's sysroot and its libaesxcl.
- `-Src` also writes `out-gemx\src`. In it, `gemx\build.sh` builds AESBuilder on GemX itself with `aesxcl-cc`, in 7 s
  with no warnings.

`gemx\test.sh` runs 8 tests under `GEM.PRG /X`:
- a new C project built with `aesxcl-cc`, its ELF, and the program running;
- the designer (drops, a property, a panel's child, saved);
- a C++ project built with `aesxcl-c++`;
- Run.

All 8 passed in the GemX VM, the `dev0` disk of 2026-12-09, booted read-only by `targets\gemx-vm.py` on port 2240. They
passed for both the cross-built and the self-built AESBuilder. The Windows suite passes unchanged.

**B10b, done 2026-12-11.** The code editor on GemX is the system's `libaxcode.so.0`: AES-X's A7c (TCodeEdit with
Scintilla drawn by AESXCL in the control, GemX having no system window for it), then AES-X's `a9904bd` (the
autocompletion list and the call tip drawn as pop-ups over the editor; controls freed under the mouse forgotten by
the look's hints -- the crash after Alt+F12 back to the form; `aesxcl.h` with `<stddef.h>`). GemX's branch
`aesxcl-code` pins it (`0bd4cde`).
- `gemx\axc_none.c` (the no-editor stand-in) is gone, and AES-X's `ax_code.c` is no longer compiled into AESBuilder:
  `tools\build-gemx.ps1` links `-laxcode` and copies Scintilla's headers (their `SCI_` messages) to `out-gemx\sci`;
  `-Src` puts them beside the sources for `gemx\build.sh`.
- `build.c` takes a compiler's `/absolute/path:line:col` as it is: on GemX the error's line was never shown.
- The script's steps for the editor: `style` (the lexer's style at the caret), `complist:a,b,c` and `calltip:TEXT`
  (Scintilla's list and tip shown as `intel.c` shows them -- no clangd on GemX before B10c), `sci:N` (a Scintilla
  command, as its key sends it: 2300 Down, 2325 Escape) and `autoc` (the list's and the tip's state).

`gemx\test.sh` has 16 cases, the 8 of B10a and the editor's: a file's colours (preprocessor, keyword, string),
typing, undo, redo, save; the completion list moved and completed, a call tip shown and cancelled; a build error
shown at its line, fixed, built again; the form as text and back; C and C++ handler stubs with the caret in their
body.  In the GemX VM (the `dev0` disk, its libraries from GemX's `0bd4cde` by `LD_LIBRARY_PATH` until the disks are
made again): 16 of 16 for the cross-built AESBuilder; the one built on GemX itself (`gemx\build.sh`, 4 s) gave the
same results as it on the cases there before the completion one.  The list and the tip were
seen drawn on GEM's screen.

**B10d, begun 2026-12-11.** AESBuilder is a GemX application bundle, installed by `appinst`:
- **The bundle** (`tools\build-gemx.ps1`; `gemx\build.sh` on GemX itself makes the same, unsigned):
  `AESBuilder.axf/AESBuilder.prg`, `AESBuilder.inf` (`gemx\AESBuilder.inf`: id `org.aesx.aesbuilder`, `types =
  *.axproj` -- a project double-clicked opens in it; no `rights` line, its debugger needs `ptrace`), and
  `RESOURCE/AESBUILDER.ICO`. The icon is the space bee drawn for the Desktop's 32x32 sixteen pens as text maps
  (`gemx\aesbuilder.txt`, the bee; `aesbuilder16.txt`, its head), made an `.ICO` by GemX's `tools\mkicons.py`.
  `-Key KEY.pem` signs it with GemX's `tools\mkaxf.py`; `-GateKey` with the gates' key, for the VM's tests only.
  The empty `targets/` folder the bundle had is gone.
- **The kits are the system's.** `target_dir()` on GemX: `AESB_TARGETS`, else `targets/` beside the program when there
  is one (a build not installed), else `/System/share/aesxcl/targets` (B10c's Developer component).
- **A person's machines** for Run, `NAME.remote`, are read from `~/Developer/Targets` after the target folder's (which
  is read-only on GemX); Windows keeps them beside the target files. The "no machine" message names that folder.
- The trace has `targets: DIR, remotes DIR`; the script step `target:NAME:KEY` traces a target's value, and
  `ctl:NAME` one of AESBuilder's own controls (where, shown: the panes' splitters, which AESXCL now draws with a grip).

(2026-12-12: GemX's D51 renamed a bundle from `NAME.gbx` to `NAME.axf`, the App (AES) eXecutable Folder, and
`tools\mkgbx.py` to `tools\mkaxf.py`; AESBuilder's side follows: `out-gemx\AESBuilder.axf`, `gemx/build.sh`'s `axf/`.)

`gemx\test.sh` (18 cases): `AESB_PRG=/Applications/AESBuilder.axf/AESBuilder.prg` runs every case on the installed
AESBuilder, and two more: `installed` (the system's kits folder, `~/Developer/Targets`) and `remote` (a `.remote` in
`~/Developer/Targets` over the target's `host`). In the GemX VM (`dev0` of GemX's `ffcd131`): the signed bundle
installed by `appinst -A gate` (the gates' key in `~/.config/gemx/keys`), then 18 of 18 on the installed one; the
bundle built on GemX by `build.sh` has the `.inf` and the icon too.

Left for B10d, with B10c: the debugger (`lldb-dap`) and code help (`clangd`) on GemX; the target files' GemX edition in
`/System/share/aesxcl/targets` (B10e: the cross kits); a key injector for GemX's script runner (the editor's keys
typed, not sent as Scintilla commands); the bundle's `lang/` once AESBuilder's words are translated; signing with the
user's own key for shipping.

**B10e, begun 2026-12-11: Windows x64 from GemX.** GemX's side is AES-X's work on GemX's branch `devkit-cross`: GemX's
clang with every back end, llvm-mingw's Windows compiler-rt builtins in `/System/lib/clang/23/lib/windows`, and
`devkit.add()` putting a kits folder (`AESXCL_KITS`) into `/System/share/aesxcl/targets` -- each `NAME.ini` and
`NAME/` there (a kit folder kept with exact names only when two of its names fold together). AESBuilder's side:
- `gemx\targets\windows-x64.ini`, the target file's GemX edition (AES-X's draft, which built and ran first): kind
  `pe`, `/System/bin/clang --target=x86_64-w64-mingw32 --sysroot=${here}/sysroot -fuse-ld=lld`, `-static`, `.exe`;
  for a forms program `-mwindows` and aesxcl-cc.cmd's libraries; `guifiles` the AES's font. `pe` is any cross target
  to build.c (clang with the target's flags, as `elf`), and clangd reads a project's code as its (B9d).
- `tools\stage-gemx-kits.ps1` stages the kits folder (default `D:\claudelocal\aesxcl-kits-gemx`): `NAME.ini` and, for
  windows-x64, `sysroot\include` and `sysroot\x86_64-w64-mingw32\lib`, `\bin` (llvm-mingw's, trimmed as make-dist.ps1
  trims the bundle's `llvm\`), `include\`, `lib\` (AES-X's Windows SDK), `fonts\UNIFONT.OTF`: 188 MB.
- `gemx\test.sh`, where the kit is: a C and a C++ forms project built for Windows x64, each a PE for x86-64
  (`llvm-objdump -f`) with the font beside it.

In the GemX VM (AES-X's `dev0x` disk: `devkit-cross` with the windows-x64 kit) with AESBuilder.axf installed by
`appinst`: 23 of 23. The C program, copied back, ran on Windows (its form shown).

**The 12 Unix kits (2026-12-11):** `tools\gemx-ini.py` makes `gemx\targets\NAME.ini` for Linux, FreeBSD and NetBSD
(x64, x32, arm64, arm32) from `targets\NAME.ini` -- / paths, no `.exe`, `\$ORIGIN` (the shell runs the command); for
Linux `--rtlib=libgcc --unwindlib=libgcc` and `-stdlib=libstdc++` (GemX's clang defaults to compiler-rt, libunwind
and libc++; the Linux sysroots have GCC's), the BSDs' drivers choosing their own: AES-X's devvm.py recipe, checked in
the user's GemX VM, line for line. `tools\stage-gemx-kits.ps1` stages all 13 by default: each Unix kit from
`out\targets\NAME` as make-dist.ps1 bundles it (the sysroot's compiler and linker folders, include, lib, fonts,
extra). Names clashing by case are one file on Windows already; GemX's `devkit.kits()` keeps the others exact.

Checked on GemX (AES-X, 2026-12-12, GemX main 9d93b57): a disk with the 13 kits staged (`dev0u`) built hello.c,
hello.cc and an AESXCL form with linux-x64's, linux-arm32's, freebsd-x64's and netbsd-arm64's target files (and
windows-x64's): dev0 16 of 16 (each program's machine, loader, libaesxcl.so needed, OS note). The programs ran in
Debian x64 and arm64 (arm32's), FreeBSD x64 and NetBSD arm64 (the form there with the sysroot's X and pkgsrc
libraries sent, that VM having no pkgsrc). The sysroots as staged were enough.

**Run over SSH from GemX (2026-12-12):** `run.c`'s POSIX branch as it was: GemX's own OpenSSH (`/System/bin/ssh`, `scp`,
10.6), the machine in `~/Developer/Targets/NAME.remote` (B10d; there `UserKnownHostsFile=/dev/null`, not `NUL`).
`gemx/test.sh`, given a key that logs in to the machine itself (`AESB_SSH_KEY`): a test target `gemx-self` (the system's
cc) with its machine at 127.0.0.1 -- the program copied into a folder with a space in its name, run there over
`ssh -tt`, its output in the Messages, its exit code (3); Program Reset ends one still running, and it is gone on the
machine (`/proc` read: GemX has no pgrep). In the GemX VM (GemX main's dev0, AESBuilder.axf installed): 22 of 22.
To a Linux machine (`AESB_LINUX_REMOTE`, its `.remote` file): a new forms project built for Linux x64 and Run there,
AESXCL's library and fonts sent with it. That found the one fix: `build.c`'s list of what is sent had a `\` between
folder and file, on GemX too (`AB_SEP` now). From AES-X's `dev0u` disk (the 13 kits) to its Debian 12 x64 VM
(10.0.2.2:2223 from inside the GemX guest): the form shown on Debian's screen; `gemx/test.sh` 29 of 29.

**Run from GemX on a Windows machine (2026-12-12):** kind `pe` in `run.c`: Windows's OpenSSH runs `cmd.exe /c`, so
the folder is made with `if not exist ... mkdir`, and `aesbrun.cmd` (written beside the program, CRLF) goes with it and
runs it -- a console program in the session (output, exit code); a forms program on the signed-in person's desktop,
which an ssh session has none of: a scheduled task (`/it`, once, "AESBuilder NAME"), waited for, deleted. Program
Reset and AESBuilder's end run `taskkill` there. Two cmd.exe traps met: a line starting with a quote loses its first
and last quote (`call` first), and `%~dp0` of a batch file started by a quoted relative path is found again after a
`cd` (kept once in `HERE`). `gemx/test.sh`: stand-in ssh and scp, the commands checked (console, Reset, forms); and,
given a Windows machine's `.remote` (`AESB_WIN_REMOTE`), the real thing. On AES-X's `dev0u` disk with this PC's
OpenSSH Server, there for the test only (127.0.0.1, its firewall rule off; removed after): the console program's
output and exit code, the form on the desktop (session 1), ended with AESBuilder; 37 of 37.

Left for B10e: GemX's other CPUs (B10g); gxBasic and gxPascal on GemX (B10c) for a
Basic or Pascal project.

## B11: Basic and Pascal for every target (2026-12-11)

The user, 2026-12-11: "Make gxPascal and gxBasic available in all supported platforms and also AESBuilder can cross
compile them for all platforms".  AES-X's A11 (`doc\a11-plan.md` there) makes gx's run times -- `libgxrt.a`,
`libnprt.a`, `libbgi.a`, `libgx.a`, `libgxbasic.a`, `libgxpgui.a` and their headers -- for each target: in its kit
(`linux\cross.py` for Linux, FreeBSD and NetBSD; GemX's `tools\aesxcl.py gx`; `web\build.py gx`), each target's
test programs run on its VM.

AESBuilder builds a Basic or Pascal project for a target in two steps (`build.c`'s `lang_cross`, `lang_link`): the
SDK's `gxbasic` or `gxpascal` with `-T NAME` (the target's `#If` and `{$IFDEF}` names, its sizes) writes the C into
the project's `NAME\Debug\gen` (or `Release`); when it has no errors, the target's compiler builds that C with the
kit's gx libraries (`gxflags`, and `gxneeds` to say they are there, in `targets\NAME.ini`; GemX's `gxlibs` adds its libaes, libvdi,
libtos, which gx's run times call even in a console program) -- the forms ones with
AESXCL, `libaesxcl.so` and `fonts\` beside the program as for C.  The web: `aesxcl-cc.py --gx basic|pascal` on the
gen folder.  Errors of either step are at their `.frm`, `.bas` or `.pas` lines.  This replaces B9d's Pascal check
(a program only read as the target's) and the refusal of Basic; the target files' `pascal =` names went with it
(gxpascal `-T` has them).  `netbsd-x32.ini` gained `-march=i686` (the run time's 64-bit atomics).

Tests (`tests\test.ps1`): `pascal-target` (B9d's, now built); `console-b11-bas`, `console-b11-pas` (a console
program each, all twelve Unix targets: CPU and loader read back, its C in `gen`); `forms-b11-forms-bas`,
`forms-b11-forms-pas` (a new forms project each, all twelve, `libaesxcl.so` and fonts beside it); `web-b11-forms-*`
(the two as pages); `gemx-basic` (GemX x64, once its kit has the run times); `gemx-qemu` runs the console two on GemX.

## B13: AESBuilder on Atari TOS (begun 2026-12-13)

The user, 2026-12-12: AESBuilder running on the Atari (Hatari) builds only native TOS programs -- no cross compilers
or kits there, unlike GemX's 13.  One source tree with Windows and GemX (B10a's `port.h`, `proc_posix.c`): MiNTLib
is POSIX enough (`fork`, pipes, `waitpid`); `port.h`'s `__MINT__` part names the native target `tos-m68k` and stands
in for C11's `timespec_get` (MiNTLib's `clock_gettime`); `run.c` keeps a copied file's time with `utimes` (no
`utimensat`); `designer.c`'s `tell` is `dz_tell` (MiNTLib's `unistd.h` has a `tell`).

| Step | What | Done when |
|---|---|---|
| B13a | **Done 2026-12-13.** `tools\build-tos.ps1`: `out-tos\AESBUILD.PRG` (854 KB then; 3.1 MB with B13b's editor) cross-built on Windows with FreeMiNT's GCC 13.5 (`-m68020-60 -O2`) against the kit's `libaesxcl.a` (`targets\tos-m68k`, AES-X's A12); the Atari's libaesxcl has no TCodeEdit, so AES-X's `ax_code.c` is built in with `tos\axc_none.c` as its system side (the editor's pages there, empty), as B10a did on GemX. A screen smaller than the form's 1200 pixels (the TT's 640 x 480) gets narrower side panes when the main form is first shown (`main.c`'s `MainShow`: the left 190, the right in step), so the editor keeps the middle. `tos\test.py` runs it on an Atari TT in Hatari 2.6 (EmuTOS 1.4, FreeMiNT 1.19, XaAES) by AES-X's `tos\hatari\run.py` from the staged kit, a script played in it (`AESB_SCRIPT`), its trace read back, a screen kept in `out-tos\test\CASE\main.png` | `start` (it starts, lays out for 640 x 480, quits), `designer` (a form opened, a button, a panel and a check box in it dropped, the Inspector's caption and its error for a bad name, saved) |
| B13b | **Done 2026-12-13 (AES-X a3 2f3315c).** TCodeEdit on TOS: the kit's libaesxcl.a has ax_code.c and GemX's drawn side (ax_code_ot.c, ax_code_sci.cxx) with Scintilla's picture drawn by AESXCL itself in the ST's 8x16 system font (no cairo), `lib\libscintilla.a` and the Scintilla headers in the kit; `tools\build-tos.ps1` links the kit's line (-laesxcl -lscintilla -lstdc++ -lgem -lm) and `tos\axc_none.c` went; AESBUILD.PRG is 3.1 MB. (m68k GCC evaluates a call's arguments right to left: AESBuilder's traces were checked, none reads what another argument changes.) | `tos\test.py`'s `editor` (main.c opened, the caret moved, typed, the C lexer's style read, a word replaced, saved) and `ask-save` (a changed file at the end: the alert, Save) |
| B13c | **Done 2026-12-13.** A compiler on the Atari: FreeMiNT's native GCC 13.5.0 and binutils 2.42 for the 68020-60 (their GitHub releases `gcc-13_5_0-mintelf`, `binutils-2_42-mintelf-2`: downloaded with the user's yes into `D:\claudelocal\dl\mint-native`). `tos\native.py make` puts them, the cross toolchain's MiNTLib, gemlib and libm for the 68020-60 (the same 68k code), its headers and the kit's AESXCL and gx libraries in one `/usr` (83 MB: C++ and LTO left out) with `/usr/bin/aesxcl-cc` (the kit's link line, a bash script); `install` puts it in the TT's FreeMiNT `sys-root\usr`, enables mint.cnf's `sln ... u:/usr` and sets `TPA_INITIALMEM=65536` (cc1: "insufficient memory" with the default 1024 KB). AESBuilder on TOS: the native build's colour option GCC's (`AB_NOCOLOR`), its program a .PRG when it uses AESXCL or gui = 1, else a .TOS (`AB_NATIVE_SUFFIX`), commands by bash where there is no /bin/sh; Run starts the program on its own (no debugger there). A program over 16 MB (cc1's 23.5 MB) did not start on the Hatari TT: EmuTOS's ACSI driver takes a transfer's count as signed (32768 sectors or more read nothing), so AES-X's run.py attaches the disk as SCSI (a3 5a477fd) | `tos\test.py`'s `native-build` (a console project built on the Atari: Hello.TOS), `native-run` (built and run there, what it wrote read back), `native-forms` (the test form made as C and built there, a .PRG, run: its caption and Greek text written) |
| B13d | **Done 2026-12-13 (AES-X a3 f843654).** AESBuilder's menu bar and the designer on TOS: the bar was XaAES's -- the machine's xaaes.cnf "focus = shell" kept the desktop's menu until a menu was opened (AES-X's run.py now leaves that line out of its machine); the bar's first title from shel_read (a program XaAES starts has an empty argv[0]); a child control clipped to its parent (tos_objc_draw), so the designer's form stays in its page | AESBuilder's bar (Aesbuild File Edit Search View Project Run Tabs Help) shown and its window topped in `tos\test.py`'s screens; the designer's form cut at its page's edge |
| B13e | **Done 2026-12-14.** The bundle: **done** -- `targets\tos-atari.py` and the bundle's "AESBuilder on the Atari.cmd" make the TT's disk once, `Atari\AESBuilder-TT.img` beside AESBuilder.exe (SCSI 0: C: 384 MB, EmuTOS's FreeMiNT and XaAES with the Atari's /usr -- `tos\native.py make`'s GCC, binutils, MiNTLib, gemlib, AESXCL and gx's run times -- mint.cnf's `sln ... u:/usr` and `TPA_INITIALMEM=65536`, AESBuilder in C:\AESBUILD started by XaAES (xaaes.cnf's run line, no first focus); D: 128 MB, the user's, the examples HELLO and FORMS), then start Hatari on it in a window (the bundle's 2.6.0 or `--hatari EXE`, the user's own); the disk keeps what is saved; `--update` makes C: again, D: kept; `--fresh` both. `native.py make` (and `extras`) puts AESBUILD.PRG and examples\ beside usr\; make-dist copies `targets\tos-m68k\native` and writes the .cmd. Basic and Pascal on the Atari: **done** -- AES-X's gxbasic.ttp and gxpascal.ttp (the kit's native\, with the MiNTLib string.h clobber fix) in /usr/bin, `native.py`'s bash wrappers /usr/bin/gxbasic and gxpascal (the Windows .cmd's arguments, AESBuilder's lang_command unchanged: -gen, -windows, sources, -o; on TOS the program is a .PRG, build.c's native_output), the kit's headers in /usr/share/gx/include, the units in /usr/share/gx/pascal. GCC on the 68030 takes 35 minutes for a form program's fifteen C files (Classes, Controls, Forms ...), so the wrappers keep objects: a C file is compiled only when no reference has it byte for byte with the gen headers it includes (md5sum) -- the last build's (same flags, same cache\STAMP) and /usr/share/gx/cache's seeds, which `native.py make` makes on Windows from `tos\seed\pascal` (the template form program and a SysUtils console one: gxpascal.exe -T tos-m68k, the units' paths the Atari's -- the Atari's C byte for byte, checked -- and the cross GCC 13.5, at Release's -O1 and Debug's -g -O0): a new form project 391 s at -O1, 507 s at -g (12 of 15 objects kept), built again 269 s and 370 s (the link). An idle AESBuilder took the TT's CPU (TCodeEdit's caret blink redrew the whole editor, 2.1 s a time, the next blink always due): AES-X a3 a0c9cbf draws only Scintilla's dirty part, converts only the clipped part (a build beside AESBuilder 18 times slower before) | `tos-atari.py --check` (the disk made as for the user, booted without a window, AESB_SCRIPT by mint.cnf's setenv: AESBuilder builds HELLO there, its trace by Hatari's --conout; 150 s) and `tests\dist.ps1`'s dist-atari (the same from the bundle); `tos\test.py`'s native-basic, native-pascal (built and run by AESBuilder on the Atari: the program's file in D:\OUT) and native-basic-form, native-pascal-form (File > New Project's, built) |
| B13f | **The Atari zip (2026-12-15, the user: "a zip bundle ... to unzip it in a folder inside Atari's C:\ drive")**: `tos\native.py zip` makes `out-tos\AESBuilder-Atari.zip` (35 MB; AESBUILD\: AESBUILD.PRG, README.TXT, examples\, usr\), also the bundle's `Atari\AESBuilder-Atari.zip`.  No /usr link: AESBuilder finds `usr` beside it (`build_sdk`; `proc_exe_dir` by FreeMiNT's `/kern/self/fname`, no /proc there), the wrappers their usr from their own path (`aesxcl-cc`, `gxbasic`, `gxpascal`: `-B usr/lib/ -idirafter usr/include`, GCC's built-in /usr not moved with it), gxPascal run in usr/share/gx with relative unit paths (`pascal/rtl/...`: the C, and so the object cache's seeds, the same wherever usr is).  MINT.CNF needs FS_VFAT=C (FreeMiNT's has it) and TPA_INITIALMEM=65536 (the README). `tos\test.py --zip`: the zip in C:\AESBUILD of a TT of its own (FreeMiNT's C: as it comes), started by LAUNCH.TTP (`tos\launch.c`: autorun starts D:'s only) | zip-start, native-run, native-forms, native-basic, native-pascal-form; dist-atari-zip |

## B14: colours, themes and the editor's and shell's font (planned 2026-12-15)

The user, 2026-12-15: AESBuilder, GemX's Notepad and its console (bash and EmuCon) need colours, themes and a font
chooser for the editor and the shell.  Today all three are fixed: Fira Code 10 (GemX), Consolas 10 (Windows), the
8x16 font (TOS); TCodeEdit's syntax colours are one light set (`ax_code.c` `colours()`), Notepad's a light and a dark
set of its own, the console's ANSI colours `pc_rgb[16]` on pens 0/1 with 8x16 cells; no program keeps a font or
colour choice.  GemX's theme (`gem\lib\theme`: `.theme` files, `THEME.INF`, `AP_THEME`) has `font.mono` but no
syntax or terminal colours.

**One format, colour schemes.**  `NAME.colors`, `key = value` as a `.theme` (`#rrggbb`, `#` comments):
`label`, `dark = yes|no`; the editor's `editor.ground`, `editor.ink`, `editor.caret`, `editor.caretline`,
`editor.selection`, `editor.margin`, `editor.margin-ink`, `syntax.comment`, `syntax.keyword`, `syntax.type`,
`syntax.string`, `syntax.number`, `syntax.preprocessor`, `syntax.operator`, `syntax.error`; the terminal's
`term.ground`, `term.ink`, `term.cursor`, `term.selection`, `term.color0` ... `term.color15` (ANSI's 16).  A key left
out follows the theme (today's look), so the scheme "Theme" is an empty file.  Built in, names of our own: Theme,
Paper (light), Night (dark), Atari (the ST's white ground and black ink), Phosphor (green on black), Amber, High
contrast.  Where they are: GemX `/System/GEM/share/colors`, AESXCL's SDK and the bundle `share\colors`; a person's
own in `~/.config/gemx/colors` (GemX) or AESBuilder's settings folder.

**The choice.**  GemX: system-wide in `THEME.INF` (`mono-font = Fira Code 10`, `colors = night`), set in the
Desktop's Settings > Appearance ("Editor and terminal font": TFontDialog, monospace fonts only; "Colours": the
schemes, with a preview), `AP_THEME` to every program, which restyles at once, its font too.  Each program can
override it in its own options ("as the system's" by default): AESBuilder Tools > Options > Editor, Notepad View >
Font and Colours, the console Options > Font and Colours (per window).  Windows and TOS have no GemX theme:
AESBuilder's own settings decide (Windows `%APPDATA%\AESBuilder\AESBUILD.INF`, TOS `AESBUILD.INF` beside
AESBUILD.PRG), from the same scheme files.

| Step | Who | What | Done when |
|---|---|---|---|
| B14a | AESX (AES-X) | TCodeEdit: `ax_set_font` honoured (any installed family: `ax_code_plat.cxx` by fontconfig on GemX, GDI on Windows; TOS its 8x16/8x8 system fonts); `ax_code_set_colors(code, name)` (a scheme's name or path, NULL the theme's) and a dark syntax set when the ground is dark; restyled on `AP_THEME`; `ax_colors_list()`, the scheme reader, the built-in `.colors` in the SDK; TFontDialog `Mono` (`FNTS_MONO`, Windows `CF_FIXEDPITCHONLY`) | ax0's TCodeEdit cases with a font and each scheme, on GemX, Windows, TOS |
| B14b | GemX | **Done 2026-12-15, GemX main 6c514ac (gate gem0o)**: THEME.INF `colors` and `mono-font` (theme.h THEME_HAS_COLORS: `ax_colors_theme()` is the person's scheme, TCodeEdit the Appearance font by TF_MONO), the schemes in /System/GEM/share/colors; AESBuilder's "As the system's" follows them.  The plan: The theme library reads `mono-font` and `colors` and the scheme files; Appearance's font and colours; Notepad (`PlatGemX.cxx` any family; its syntax set from the scheme) and the console (cells from the font's size, not 8x16; ground, ink, cursor and ANSI's 16 from the scheme; restyled on `AP_THEME`); EmuCon and bash follow the console | a GemX gate: a font and a scheme chosen, Notepad and both consoles show them without a restart |
| B14c | AESBuilder | **Done 2026-12-15 on Windows, against AES-X c89e5cb (B14a)**; the TOS and GemX builds compile with it (GemX shows the fonts and schemes once its AES-X pin moves to c89e5cb): `settings.c` (`AESBUILD.INF`; `AESB_SETTINGS` the tests' own), Tools > Options (`dlg_options`), `editor_style`/`editor_restyle`, the script's `setting:`, `savesettings`, `codefont`; tests `options-set`, `-kept`, `-cancel`, `-ok`. The scheme calls (`ax_code_set_colors`, `ax_colors_list`, `ax_colors_label`, `ax_colors_add_dir`, `AX_FDFIXEDPITCHONLY`) are `#ifdef AX_FDFIXEDPITCHONLY`, B14a's mark, so an older SDK still builds it. Tools > Options (an AESXCL form): Editor page, font (TFontDialog, mono), size, colour scheme with a preview, "as the system's" on GemX; `settings.c` (`AESBUILD.INF`); applied to every open editor; the debugger's and diagnostics' marks readable on a dark ground | tests: options set, kept, applied; Windows, GemX, TOS |

## Where things are

- This repository: `C:\Users\panos\ClaudeSpace\AESBuilder` (`main`), work in
  `D:\claudelocal\wt\AESBuilder`; GitHub `panospodimatas/AESBuilder` (private).
- AES-X (AESXCL, the SDK): `C:\Users\panos\ClaudeSpace\AES-X`; the SDK is built by
  its `spike\build.ps1` into `spike\out\sdk`.
- Scintilla 5.6.7 and Lexilla 5.5.4 built with llvm-mingw: `D:\claudelocal\scintilla-llvm\<arch>`.
- NappBuilder (the IDE this one follows): `C:\Users\panos\ClaudeSpace\NappBuilder`.

## B15: Ada (gxAda's stage 4, asked 2026-12-26)

On gxAda, AES-X's Ada compiler (`lang\doc\gxada.md` there), which has AESXCL's Ada units. File > New > Forms Application - Ada
makes a project of four files:

- `hello.adb`: the program, `Unit1.Layout.Load; AESXCL.Application.Run (Unit1.Form1);`. A new form adds its own two lines.
- `Unit1.xfm`: the form.
- `unit1.ads`: the package `Unit1` (GNAT wants file names in lower case). Between two comment lines it is the IDE's: the
  form's type with a field for each component, the form, and its handlers' declarations. The rest is the program's.
- `unit1.adb`: the handlers' bodies, `Button1_Click`. The designer adds a new one before the package's end.

How it works (`src\adaunit.c`):

- **A form is part of the program.** Each build makes a child package, `gen\ada\unit1-layout.ads` and `.adb`: the form's text,
  and its names bound to the package's components and handlers. No `.xfm` ships with the program, and the compiler checks
  that every handler exists and has the right parameters.
- **Names.** Ada refuses some names that a form takes: `Exit` becomes `Exit_Item`, `my__name` becomes `my_name`.
- **What AESXCL for Ada lacks.** `TCodeEdit` has no Ada type, so it shows but the program does not reach it. `OnDestroy` and
  `OnStatusChange` are left out of the program with a warning.
- **Build.** One command, `gxada`, for every target it has a kit for. The project's `cflags` are its options, and C files go
  with it. A target without a kit says so (`gxAda has no ...`).
- **Newer events** (2026-12-26). `OnKeyUp`, and a form's `OnActivate` and `OnDeactivate`: in the Object Inspector of Ada
  projects only (`ada_events`). The other languages' lists do not have them.
- **Debugger.** lldb-dap as for the others, with gxAda's script for Ada's strings and decimal types. gxAda's `-g` was changed
  for it. The compiler's own variables are left out, and the stack shows `unit1.work`.
- **Code help** (2026-12-26). AdaCore's Ada Language Server (its ready Windows build, a separate program under the GPL-3.0),
  from gxAda's `lsp\` folder: errors as typed, completion, a call's parameters, Find Declaration, and Search > Format Source
  (Ctrl+D). `intel.c` gives it a GNAT project in `gen\ada` (`code.gpr`, `code.cgpr`, `als.json`) made for the active target.
  What had to be worked around:
  - It completes a bare name only inside an expression, not at a statement's start. So AESBuilder asks with the name in
    brackets behind a dummy call, in a text the editor does not show.
  - It counts places in UTF-16 units, not in bytes as clangd does.
  - It looks at a file only when the text is sent, so a file is sent again when its tab comes to the front.
  - It cannot open a folder with other than English letters in its name. Code help is off there, and the status bar says why.
  - Names that need a `with` first are left out of the list.
  - Its very first start took 40 s here, while it read gxAda's sources. Later starts take under a second.
- **Editor.** Ada's colours are AESXCL's `AX_LANG_ADA` (AES-X, branch `gxada`); with an older AESXCL, Ada is plain text.

Tests: `tests\ada.ps1` (`test.ps1` runs it too).

Not done:

- **AESBuilder on GemX.** gxAda runs on Windows only.

## B16: other systems' compilers, downloaded (asked 2026-12-26)

The user: AESBuilder has by default only its own system's compilers, for all languages. In the settings a person downloads
the cross compilers for any supported system, and AESBuilder installs them. All of them are on AES-X's GitHub.

- **Packages** (`tools\make-packages.py`, from the full bundle and gxAda's folder). `AESBuilder-windows-x64-VERSION.zip` is
  AESBuilder with C, C++, Basic, Pascal and Ada for Windows x64, and (since 2026-12-28) with C, C++, Basic and Pascal for
  the web. Every other system is one zip with its files for all its
  languages, unpacked over AESBuilder's folder. What several systems share is a package of its own that comes with them:
  `llvm-all` (RISC-V's LLVM) and `python` (the web's and the Atari's). `packages.txt` lists them with sizes and SHA-256.
- **gxAda** is in `sdk\ada`. Its settings there name the bundle's own folders: `targets\NAME\sysroot`, and `llvm\` for Windows
  x86 and arm64, so nothing is there twice.
- **The place**: `github.com/panospodimatas/AES-X/releases/download/kits-1/`. The tag's number is the packages' format, so a
  later AESBuilder with other needs reads another one. `AESB_PACKAGES` names another place (http only for this PC).
- **`src\packages.c`**: Windows's own `curl.exe` and `tar.exe` do the work, a timer looks after them. A stopped download goes
  on where it was. A package is unpacked only when its SHA-256 is the list's. While it is unpacked `targets\NAME.part` is
  there, and the system counts as not installed. `targets\NAME.pkg` keeps the version, so a newer one shows as such.
- **The window**: Tools > Options > Compilers. A build for a system that is not installed says where to get it.
- **Licences and sources** (`tools\licences.py`). Each package has `licences\NAME`: `PARTS.txt` (each part, its version,
  licence and source) and the licences' texts. The GPL and LGPL parts' source archives, at the versions the binaries were
  made from, go beside the packages as `sources-GROUP.tar`; `tools\sources.tsv` has their addresses and SHA-256.
  What no build needs is not in the packages: GNU make, `gendef`, Python's own packages, Hatari's `capsimg.dll` (its terms
  are not free; `tools\capsimg.c` stands in for it, as Hatari does not start without one) and the plug-ins of GemX's programs.
- **What a person gets on each system** (the user, 2026-12-27): on Windows one zip with every compiler for Windows x64 and the
  web, nothing downloaded for the PC itself; on GemX the compilers are the system's own; for the others a script or a guide
  tells how to install their compilers. The compilers for other systems stay downloads.
- **The web in the Windows zip**: the web package's and python's files, each package's `.pkg` and licences too, so the window
  shows the web as installed, and says when a newer one is there. Of Emscripten only the programs that `emcc` runs are packed
  (`WEBBIN`): the web package went from 679 MB to 268 MB. Its own Python is not in the Windows zip: `targets\web.ini` gives
  Emscripten the package `python` (`EMSDK_PYTHON`). The web package keeps it, for an AESBuilder whose `web.ini` is older.
- **Ada in the menu** (2026-12-28): File > New has it only where `gxada` is (`build_has_ada`), so not on GemX and the Atari.
- **The Atari zip's licences** (2026-12-28): `AESBUILD\licences`, `PARTS.txt` and the texts of what runs or links there
  (`ON_ATARI` in `tools\licences.py`). Its sources are in the release's `sources-atari.tar`.

Tests: `tests\packages.ps1` (native only, with nothing but Windows's folders on the PATH; no server, a damaged package, a
stopped one, an unfinished one, an install; `-All`: every system, a program built in each language).

Not done:

- **A new version** of the packages: each upload to AES-X's releases needs the user's yes (the first: `kits-1`, 2026-12-27).
- **Removing** an installed system in AESBuilder.
- **AESBuilder on GemX**: its kits are still the system's (its Developer component).
- Ada has no Atari TOS and no web; GemX has a kit for x64 only.
