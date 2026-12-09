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
| B9 | The other systems, following AES-X's shells (GemX A7, Linux and BSD A8, macOS A9, the web A10) | the same tests pass there |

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
  basic-debug. Not yet: clangd-like help for Basic (no language server), VB6's `.frm` header written.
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

The Object Inspector wants a grid and the Structure view a tree view: AESXCL's A3c brings
`TStringGrid`, `TValueListEditor` and `TTreeView`. Until then B3 uses list boxes and edit fields.

## Where things are

- This repository: `C:\Users\panos\ClaudeSpace\AESBuilder` (`main`), work in
  `D:\claudelocal\wt\AESBuilder`; GitHub `panospodimatas/AESBuilder` (private).
- AES-X (AESXCL, the SDK): `C:\Users\panos\ClaudeSpace\AES-X`; the SDK is built by
  its `spike\build.ps1` into `spike\out\sdk`.
- Scintilla 5.6.7 and Lexilla 5.5.4 built with llvm-mingw: `D:\claudelocal\scintilla-llvm\<arch>`.
- NappBuilder (the IDE this one follows): `C:\Users\panos\ClaudeSpace\NappBuilder`.
