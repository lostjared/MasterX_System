# MXVM -- Virtual Machine, Compiler & Code Generator

**MXVM** is a custom virtual machine and compiler suite written in modern C++20.
It provides a RISC-style bytecode language with an interpreter, a Pascal-subset
compiler frontend, an optional [ls-C frontend](#ls-c-frontend), and native x86-64 code generators targeting Linux (System V ABI),
macOS (Darwin), and Windows (Win64), plus an experimental Darwin ARM64
backend selected with `--target macos-arm`. The experimental LLVM backend
emits textual LLVM IR directly from MXVM instructions.

> **Experimental / educational project -- not intended for production use.**

> **[Download PDF Reference Manual](https://lostsidedead.biz/MXVM/doc/MXVM_Reference.pdf)**

---

## Architecture Overview

| Layer | Component | Description |
|-------|-----------|-------------|
| **Frontend** | Scanner / Lexer | Tokenises `.mxvm` and `.pas` source files |
| **Frontend** | Parser / AST | Builds a typed abstract syntax tree |
| **Frontend** | Validator | Scope-based semantic analysis and type checking |
| **Middle** | Code Generator | Emits MXVM bytecode from the AST |
| **Backend** | Interpreter | Stack-based execution engine for bytecode |
| **Backend** | Native Codegen | Native assembly output (System V, Win64, Darwin x86-64, Darwin ARM64) |
| **Backend** | Register allocation | Gives frequently used loop variables priority on System V, Win64 and Darwin ARM64. Preserves values across calls according to each ABI. |
| **Backend** | Peephole Optimizer | Post-generation assembly cleanup passes |
| **Runtime** | Module System | Dynamically loaded C shared libraries (`io`, `std`, `string`, `sdl`) and Pascal unit linking |

---

## Building

```bash
git clone https://github.com/lostjared/MXVM.git
cd MXVM && mkdir build && cd build
cmake .. && make -j$(nproc)
```

Requires a C++20 compiler and CMake 3.16 or later (3.21 on Windows).
Native builds require the libffi development headers and library. Install
`libffi-dev` on Debian-based systems, `libffi` on Arch, or
`libffi:x64-windows` with vcpkg for an x64 MSVC build. On macOS, use
the SDK's libffi or an installed copy. The WebAssembly target uses Emscripten.

Use [mxvk_gl](modules/mxvk_gl/README.md) to link MXVK apps against WebGL 2
and build the browser versions of Dark Side, Mutatris, and Space Rox.

The native interpreter uses libffi for C calls in the `std`, `io`, `string`,
`sdl`, `gfx`, `lsc`, and `mxvk` modules. Existing module declarations, bytecode, and native
C entry points use the same interfaces. Modules built with the earlier MXVM
callback interface still load through that interface.

To build the optional `sdl` module, install the SDL3 and SDL3_ttf development
libraries. Configure with `-DWITH_SDL=ON` from the `build` directory.

```bash
cmake .. -DWITH_SDL=ON
cmake --build .
```

On Linux, CMake finds the SDL libraries through `pkg-config`. On macOS and
Windows, it uses the SDL3 and SDL3_ttf CMake package files.

Release builds use MSVC `/O2` or GCC/Clang `-O3`. Unix GCC/Clang builds
additionally use link-time optimization through CMake IPO; Windows MinGW
keeps IPO disabled because it conflicts with MXVM's export-all-symbols DLL
linking. Debug builds retain normal debug settings.

### ls-C frontend

`lsc2mxvm` parses and validates one ls-C translation unit with the installed
MXParser SDK and emits textual MXVM IR. The generated program runs independently
of MXParser. No ls-C interpreter or native module is loaded during conversion.

The IR follows the `mxx` conventions for `call`, `FUNC_` and `PROC_` routines,
loop labels and string constants. Initialized scalars with no address taken
can use named MXVM variables. The frontend reuses scratch slots between
statements and saves live routine storage for recursion. Simple literal
prints and bounded integer loops can run entirely as MXVM instructions.
Arrays, addressable objects, dynamic formats and potentially overflowing
integer operations use checked helpers with a shared `LSC_CHECK` routine.
Rebuild the `lsc` runtime with the frontend for the bulk literal helpers.

Native MXVM builds accept three values for `WITH_LSC`.

- `AUTO` (default) builds `lsc2mxvm` when CMake finds MXParser and MXLex and
  skips it otherwise.
- `ON` requires both packages and fails configuration if either is missing.
- `OFF` skips the frontend and its package search.

CMake searches its regular package locations first. It also checks for an
SDK in a sibling `MXParser` directory beside MasterX_System or MXVM, under
`build_release/install`, `build/install`, `install`, or the directory itself.
The sibling must contain installed CMake packages. For another location,
set `CMAKE_PREFIX_PATH` to the SDK prefix. To switch a previously configured
build back to automatic detection, pass `-DWITH_LSC=AUTO`.

The SDK exports a C++23 compiler requirement for this target. The
rest of MXVM keeps its C++20 setting. Use the same toolchain and architecture
as the installed SDK. Retain the vcpkg toolchain argument on Windows.

From the repository root, with the installed tools on your PATH after installation,
the following commands build and run the [example](src/cfrontend/example.c).

```sh
cmake -S compiler/MXVM -B build/mxvm -DWITH_LSC=ON -DCMAKE_PREFIX_PATH=/path/to/sdk
cmake --build build/mxvm --config Release
ctest --test-dir build/mxvm -C Release -R mxvm_lsc_frontend --output-on-failure
cmake --install build/mxvm --config Release --prefix /path/to/install

lsc2mxvm compiler/MXVM/src/cfrontend/example.c -o example.mxvm
mxvmc example.mxvm
mxvmc example.mxvm --action translate --target bytecode -o example.mx
mxvmc --run example.mx
mxvmc example.mxvm --action compile --target generic
```

The example prints `total=26, average=13.0`. Omit `-o` to write a sibling
`.mxvm` file or use `-o -` for standard output. The program identifier uses
the source stem prefixed with `lsc_` so the default generic C output
(`lsc_example.c`) stays separate from the ls-C input. The usual `mxvmc` targets
and options apply, including `--vc` for generic compilation with MSVC.

Pass `-` as the input filename to read one translation unit from standard
input. Output then defaults to standard output. This mode still requires a
complete program. Use `int main(void)`, `void main(void)` or
`int main(int argc, char **argv)`. An integer result becomes the MXVM
exit status. With the two-parameter form, `argv[0]` is the MXVM launcher or
compiled executable name and `argv[argc]` is null. Pass arguments after `--`.

#### Using the same modules as mxx

The [modules example](src/cfrontend/modules.c) uses `std` and `string`.
These commands print `hello has 5 bytes, sqrt(81) = 9.0`.

```sh
lsc2mxvm compiler/MXVM/src/cfrontend/modules.c -o modules.mxvm
mxvmc modules.mxvm -- hello
```

Start a source file with one or more `using` declarations, such as
`using std;` and `using string;`. Alternatively, supply `--module std --module string`
after the input filename or declare individual typed function prototypes.
Only modules used by generated calls appear in the IR. The frontend uses
the same native symbols and module files as Pascal.

| Module | Examples and conventions |
| --- | --- |
| `std` | `sqrt`, `pow`, `sin`, `rand`, `toupper`, `atoi`, `argc`, `argv` |
| `string` | `strlen`, `strcmp`, `strfind`, `pos`, `strtoint`, `inttostr`, `realtostr`, `copy`, `insert`, `delete` |
| `io` | `seed_random`, `rand_number`, `fopen`, `fputs`, `fsize`, `fseek`, `feof`, `fclose`. Store file IDs in `unsigned long long`. An open failure returns zero. |
| [`cstd`](#ls-c-standard-library) | ls-C file and console I/O, formatted strings, memory, math, character classification, regular expressions, directory listings and time. |
| `sdl` | Use the Pascal prefix, for example `sdl_init`, `sdl_create_window`, `sdl_poll_event`, `sdl_quit`. Execution requires `WITH_SDL=ON`. |
| [`gfx`](#ls-c-graphics-module) | Use `using graphics;` or `using gfx;` for the ls-C `gfx_*` API. Execution requires the installed `ls-graphics` library. |
| `mxvk` | Use `mxvk_open_window`, `mxvk_present`, `mxvk_close` and the other compatible MXVM exports. `mxvk_open` selects a window with vsync. Execution requires `WITH_MXVK=ON` and the MXVK runtime. |

The option `--imports path/to/declarations.ls-h` reads typedefs and `__import__`
prototypes from an existing MXParser header. Conversion does not load
arbitrary shared libraries. Calls must resolve to an ls-C definition or
a compatible [MXVM binding](src/cfrontend/imports.cpp). Other variadic imports,
native output buffers and raw host pointers are unsupported.

#### ls-C standard library

Use `using cstd;`, pass `--module cstd`, or load the SDK's `cstd.ls-h` with
`--imports`. The [scores example](src/cfrontend/scores.c) writes `scores.txt`
in the working directory, reads it back with `cstd_fgets` and parses the
record with `cstd_sscanf`. From the MXVM source directory, run

```sh
lsc2mxvm src/cfrontend/scores.c -o scores.mxvm
mxvmc scores.mxvm --action translate --target bytecode -o scores.mx
mxvmc --run scores.mx
```

The frontend reuses MXVM's standard math and string operations. The `lsc`
runtime checks virtual pointers, file IDs, `stdin`, `stdout`, `stderr` and
formatted arguments. Scanning supports integer and floating conversions,
field widths, assignment suppression, `%s`, `%c`, scansets and `%n`.
Use byte arrays for block I/O and release `cstd_readfile` results with
`cstd_free`. Close files, regex captures and directory listings with
`cstd_fclose`, `cstd_regex_close` and `cstd_dir_close`.

The [`cstd` module](modules/cstd/api.def) loads the installed SDK for
additional math, character, string, regex, directory, console and time calls.
Programs that use these calls need `cstd.dll`, `libcstd.so` or `libcstd.dylib`
and its dependencies at runtime. CMake searches the SDK installation and
accepts `-DCSTD_RUNTIME_LIBRARY=/path/to/library`. Set `MXVM_CSTD_LIBRARY`
to an absolute library path to override discovery at runtime. The compiler
can emit IR without loading that library.

`cstd_eval` needs a live interpreter and cannot be compiled to MXVM.

#### Runtime and limits

Enabling the frontend also builds and installs the `lsc` module. Keep it with
the other MXVM modules when deploying IR or bytecode. Native compilation links
the static module and the C++ runtime. On Windows use the installed MSVC
libraries with `--action compile --target generic --vc`. The GNU Windows
assembly toolchain requires matching MinGW static archives for all used modules.

The frontend supports typed functions and recursion, declarations, typedefs,
enums, arrays, structs, pointers, scalar expressions, loops, switch fall-through
and conditional expressions. The runtime checks object bounds, lifetimes,
uninitialized reads, signed arithmetic and shift counts. Unsigned division and
remainder support the full 64-bit range. `float` rounds to binary32 and
`double` and `long double` use binary64.

- `printf` and `lsprintf` accept literal and runtime formats, dynamic width and
  precision, numeric conversions, `%c`, `%s`, virtual addresses with `%p`,
  checked count writes with `%n`, and `%%`. A formatting error exits with
  status 1. Each formatted result is limited to one MiB.
- The runtime allows one MiB of live logical object storage and 4096 saved
  recursive temporaries. Storage is typed. Byte-level type punning is unsupported.
  `using std;` provides `malloc`, `calloc` and `free`. Zero-sized and over-limit
  heap requests return null. Native string results are copied into the ls-C heap.
  Free these copies when finished. The runtime releases outstanding storage and
  closes open streams when the program exits.

### Loading the MSVC tools on Windows

MSVC builds install two helper scripts beside `mxvmc.exe`, normally under
`C:\acmx\masterx\bin`:

From **Command Prompt**, call the batch file so its environment remains in the
current command shell:

```bat
call C:\acmx\masterx\bin\setup-msvc-x64.bat
mxvmc program.mxvm --action compile --target generic --vc
```

From **PowerShell**, dot-source the PowerShell script. If script execution is
blocked, the first command enables scripts only for the current PowerShell
process:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
. C:\acmx\masterx\bin\setup-msvc-x64.ps1
mxvmc program.mxvm --action compile --target generic --vc
```

The batch file cannot change the environment of its parent PowerShell process;
use the PowerShell script when working from PowerShell.

## Running

> **Note:** The `.mxvm` extension is optional — if you omit it, `mxvmc` will append `.mxvm` automatically (e.g. `mxvmc program` is equivalent to `mxvmc program.mxvm`).

| Mode | Command |
|------|---------|
| **Interpret** | `mxvmc program.mxvm --path /usr/local/lib` |
| **Compile -> Assembly** | `mxvmc program.mxvm --path /usr/local/lib --action translate` |
| **Compile -> macOS ARM64 Assembly** | `mxvmc program.mxvm --path /usr/local/lib --action translate --target macos-arm` |
| **Translate -> portable C** | `mxvmc program.mxvm --action translate --target generic -o program.c` |
| **Translate -> LLVM IR** | `mxvmc program.mxvm --action translate --target llvm -o program.ll` |
| **Compile via LLVM** | `mxvmc program.mxvm --action compile --target llvm` |
| **Compile -> portable C executable** | `mxvmc program.mxvm --action compile --target generic` |
| **Compile portable C with MSVC** | `mxvmc program.mxvm --action compile --target generic --vc` |
| **Compile portable C with a toolchain** | `mxvmc program.mxvm --action compile --target generic --toolchain x86_64-w64-mingw32` |
| **Compile -> Executable** | `mxvmc program.mxvm --path /usr/local/lib --action compile` |

Generic C compilation defaults to `gcc -O3`. Use `--toolchain PREFIX` for
`PREFIX-gcc -O3` or `--vc` for `cl /O2 /MD`.

The generated C uses the bundled modules' native prototypes and standard C
headers. Third-party MXVM module declarations contain symbol names only.
The generic C backend reports an error when a call requires a C signature
it cannot resolve.

### Direct LLVM backend

```sh
mxvmc program.mxvm --action translate --target llvm -o program.ll
mxvmc program.mxvm --action compile --target llvm
mxvmc program.mxvm --action compile --target llvm --opt-level 2 -o demo
```

Translation emits one LLVM module containing the program
and its MXVM objects, with typed instructions, basic blocks, function calls
and declarations for native imports. Compilation keeps `<program-name>.ll`
in the working directory and runs Clang on that IR. The executable defaults
to the declared program name, with `.exe` on Windows. For compilation, `-o`
names the executable. The saved IR is the input to optimization. Clang uses
`-O3` by default. Set `--opt-level` to `0`, `1`, `2`, `3`, `s` or `z`.

Use a Clang with opaque pointer support on PATH or set `CLANG` to its
executable path. On Windows, run `init-mx.ps1` to select MSYS2 UCRT64 and
the MinGW static archives. For MSVC libraries use `--vc` in an x64 Visual
Studio developer shell with Clang available. Rebuild older GCC release
module archives if they contain only GCC LTO data.

On macOS, both translation and compilation ask the selected Clang for its
LLVM target triple, including the macOS deployment version. Set
`MACOSX_DEPLOYMENT_TARGET` before running `mxvmc` if you need a particular
minimum version. Use the same environment if you compile the saved IR
separately. If detection fails, translation still works and omits the triple.
An explicit `--toolchain` skips detection and is written verbatim.

With LLVM, `--toolchain` accepts a 64-bit Clang target triple such as
`aarch64-unknown-linux-gnu`. Cross-linking requires a matching linker,
target libraries and MXVM archives selected with `--path`. The backend
supports the built-in native signatures and reports unknown imports.
It uses 64-bit pointers and a checked stack of 65,536 VM slots.

MXVK support is optional. CMake enables `WITH_MXVK` automatically when an
`ls-mxvk` runtime is found; otherwise it is disabled. Override detection with
`-DWITH_MXVK=ON` or `-DWITH_MXVK=OFF`.

The Pascal Mutatris example is optional. Enable it with
`-DWITH_MUTATRIS=ON`. Its generated `MutatrisAssets.pas`, `data/`, and
compiled `shaders/` are kept beside the Pascal source in
`examples/mxvk/mutatris` and are used by default. To use a separately built
asset directory, override it with
`-DMXVM_MUTATRIS_ASSET_DIR=/path/to/mutatris-assets`. The install copies the
Pascal source and selected assets into `examples/mxvk/mutatris`.

[SuperMasterKong](src/frontend/pas/SuperMasterKong/README.md) is a Pascal
platform game that uses SDL3 and SDL_ttf. Its source units, sprites, and nine
levels are installed under `examples/pascal/SuperMasterKong`. Build MXVM with
`-DWITH_SDL=ON` to run it.

The Pascal Asteroids example sources are installed with the Pascal examples.
To include its runtime data files, first build the staged example assets as
described in `src/frontend/pas/Asteroids/README.md`, then configure MXVM with
`-DWITH_MXVK=ON -DWITH_ASTEROIDS=ON`. Set
`-DMXVM_ASTEROIDS_ASSET_DIR=/path/to/asteroids-pascal` if the staged assets
are not in the default `${CMAKE_BINARY_DIR}/asteroids-pascal` directory. The
build compiles the staged Pascal sources into `Asteroids.mx`, then install
places that bytecode and the built `data/` files under
`examples/pascal/Asteroids`, where the game expects them when launched from its
installed example directory.

When MXVK is enabled, Linux and macOS installs include the Darkside Pascal
demo assets under `examples/mxvk/data`.

### ls-C graphics module

The `gfx` module exposes all 26 [ls-C graphics functions](modules/gfx/api.def)
to MXVM IR, bytecode, Pascal and ls-C. It uses the existing `ls-graphics`
runtime for the window, persistent canvas, images, events and timing. It can
run independently of the MXVM `sdl` module and the MXParser compiler SDK.

Native builds enable the bridge by default. Pass `-DWITH_GFX=OFF` to omit
it. To build the external runtime, configure MXParser with
`-DWITH_SDL3_DEMO=ON` and install it with its SDL3 dependencies.
Use `-DCMAKE_PREFIX_PATH=/path/to/sdk` or
`-DGFX_RUNTIME_LIBRARY=/full/path/to/library` when configuring MXVM.
To select the runtime at launch set `MXVM_GFX_LIBRARY` to the full path
of `ls-graphics.dll`, `libls-graphics.so` or `libls-graphics.dylib`.
An explicit override takes precedence over automatic discovery.

Run the [ls-C example](examples/gfx/demo.c) from the repository root with
the installed tools on your PATH. Press Escape to exit or let the animation
finish. Passing a program argument renders just one frame.

```sh
lsc2mxvm compiler/MXVM/examples/gfx/demo.c -o demo.mxvm
mxvmc demo.mxvm
mxvmc demo.mxvm --action translate --target bytecode -o demo.mx
mxvmc --run demo.mx -- smoke
```

In ls-C, use `using graphics;`, `using gfx;` or the corresponding
`--module` option. Pascal recognizes `gfx_*` calls directly. In handwritten
IR, add `section module { gfx }` and call the same names, for example
`invoke gfx_open, title, 640, 400` followed by `return status`.
See the [IR test](tests/fixtures/native_ffi_gfx.mxvm) for a complete sequence.

- Check `gfx_open` for success before drawing. Use `gfx_present` to display
  the canvas and `gfx_close` when finished.
- `gfx_poll` returns -1 on error, 0 when idle, 1 for quit, 2 and 3 for key
  down and up, 4 for mouse motion, and 5 and 6 for mouse button down and up.
- `gfx_image_load` returns a positive image ID or zero on failure. Release
  each ID with `gfx_image_free`. Image paths are relative to the program's
  working directory. BMP requires SDL 3.2 or newer and PNG requires SDL 3.4.

### MXVK compatibility module

MXVM includes an `mxvk` module with the same `mxvk_*` ABI exported by the
MXParser/ls-C MXVK module. Add `mxvk` to a program's module section:

```mxvm
section module { mxvk }
```

The MXVM wrapper forwards calls to the existing ls-C library at runtime. On
macOS, compiling with the bundled MXVM libraries records the runtime directory
in the executable's search path. The wrapper also checks the standard
MasterX app locations. For a custom installation, set
`MXVM_MXVK_LIBRARY` to its full library path when it is not on the system
library path (for example, `C:\path\to\ls-mxvk.dll` on Windows or
`/path/to/libls-mxvk.so` on Linux).
On Linux, the wrapper also searches MasterX's installed
`share/applications/MasterX/modules` directory relative to the executable's
installation prefix and under `XDG_DATA_HOME` (default `~/.local/share`).

---

## MXVM Bytecode Language

Every `.mxvm` file is wrapped in a `program` block with **data**, **module**, and **code** sections:

```
program MyApp {

  section data {
    int    counter = 0
    float  pi      = 3.14159
    string msg     = "Hello, MXVM!\n"
    ptr    buffer  = null
    byte   flags   = 0
  }

  section module { io, string, std }

  section code {
  start:
    print msg
    add counter, counter, 1
    cmp counter, 10
    jl  start
    done
  }
}
```

### Data Types

| Type | Size | Description |
|------|------|-------------|
| `int` | 64-bit | Signed integer |
| `float` | 64-bit | Double-precision floating point |
| `string` | varies | NUL-terminated string (optional max-length: `string name, 256`) |
| `ptr` | 64-bit | Opaque pointer (for `alloc`/module use) |
| `byte` | 8-bit | Unsigned byte |
| `label` | -- | Code address (for indirect jumps) |

### Key Instructions

| Category | Instructions |
|----------|-------------|
| **Arithmetic** | `mov`, `add`, `sub`, `mul`, `div`, `mod`, `neg`, `or`, `and`, `xor`, `not` |
| **Branching** | `cmp`, `jmp`, `je`, `jne`, `jl`, `jle`, `jg`, `jge`, `jz`, `jnz`, `ja`, `jb` |
| **Memory** | `load`, `store`, `lea`, `alloc`, `realloc`, `free` |
| **Stack** | `push`, `pop`, `stack_load`, `stack_store`, `stack_sub` |
| **I/O** | `print`, `string_print`, `getline` |
| **Calls** | `call`, `ret`, `invoke`, `return`, `done`, `exit` |
| **Conversion** | `to_int`, `to_float` |

All instructions use **destination-first operand order** (RISC convention).

### Object System

Separately compiled units (`object` blocks) can be linked into a main program
and referenced with dot notation: `call Utils.print_line`.

---

## Pascal Frontend

MXVM includes a Pascal-subset compiler that parses Pascal source, builds a typed AST,
validates semantics, and emits MXVM bytecode.

### Supported Features

- **Case-insensitive** keywords and identifiers
- **Types**: `integer`, `real`, `boolean`, `char`, `string`, typed pointers (`^Type`),
  fixed arrays (`array[lo..hi] of T`), dynamic arrays (`array of T`), records
  (including variant records), enumerated types, sets (`set of T`), and file types
- **Control flow**: `if/then/else`, `while/do`, `for/to/downto`, `repeat/until`,
  `case`, `break`, `continue`, `exit`, `goto`/`label`
- **Procedures & functions** with by-value and `var` (by-reference) parameters,
  nesting, and recursion
- **Result variable**: functions can return values via `result := ...` (Delphi style)
  or by assigning to the function name
- **With statement**: shorthand access to record fields (`with rec do begin ... end`)
- **Sets**: `set of T` with `in`, `+` (union), `-` (difference), `*` (intersection),
  `include`, `exclude`
- **File I/O**: Pascal-style `file` type with `assign`, `reset`, `rewrite`, `append`,
  `close`, `eof`, file-parameterized `writeln`/`readln`
- **Packed**: `packed record` and `packed array` accepted (no layout effect)
- **Enumerated types**: `type Color = (Red, Green, Blue);` with `ord`, `succ`, `pred`, `inc`, `dec`
- **Variant records**: `case tag: type of` inside records (union semantics)
- **Units** (separately compiled modules with `interface` / `implementation` sections)
- **Qualified names** for cross-unit calls (`UnitName.Routine`); variables and constants
  from other units must always be qualified
- **Operators**: arithmetic, relational, logical, string concatenation, pointer
  dereference (`^`) and address-of (`@`)
- **Dynamic arrays**: `SetLength`, `Length`, `High`, `Low`
- **Pointers**: `new`, `dispose`, `@` (address-of)
- **Doubled-quote strings**: `'It''s'` produces `It's` (standard Pascal convention)
- **Built-in routines**: I/O (`write`, `writeln`, `readln`), math (`abs`, `sqrt`,
  `sin`, `cos`, `pow`, ...), string ops (`length`, `pos`, `copy`, `insert`, `delete`),
  memory (`malloc`, `calloc`, `free`, `memcpy`), system (`halt`, `system`, `rand`)

### Example

```pascal
program FactorialDemo;

function Factorial(n: integer): integer;
begin
  if n <= 1 then
    Factorial := 1
  else
    Factorial := n * Factorial(n - 1);
end;

var i: integer;
begin
  for i := 1 to 12 do
    writeln(i, '! = ', Factorial(i));
end.
```

### Compiling Pascal with `mxx`

| Mode | Command | Description |
|------|---------|-------------|
| **Legacy** | `mxx source.pas output.mxvm` | Compile a single file to a named output |
| **Explicit I/O** | `mxx -i source.pas -o output.mxvm` | Explicit input/output flags; `-o` is optional — when omitted, the output filename is derived from the `program` or `unit` name declared inside the source file (e.g. `program Test;` → `Test.mxvm`) |
| **Batch** | `mxx -c source1.pas source2.pas ...` | Compile multiple files; each output filename is derived from the declared `program`/`unit` name inside the file |

```bash
mxx MathUtils.pas MathUtils.mxvm    # legacy: explicit output name
mxx TestMain.pas TestMain.mxvm      # legacy: explicit output name
mxx -i TestMain.pas -o TestMain.mxvm  # explicit I/O flags
mxx -i TestMain.pas                   # -o omitted: reads 'program TestMain;' -> TestMain.mxvm
mxx -c MathUtils.pas TestMain.pas   # batch: reads declared names -> MathUtils.mxvm, TestMain.mxvm
mxvmc TestMain.mxvm -x .            # run with object path
```

Functions and procedures from another unit can be called with qualified
names (`MathUtils.Add(3, 4)`) or unqualified (`Add(3, 4)`).  Variables
and constants from other units must always be qualified
(`MathUtils.counter`, `MathUtils.MAX_VALUE`).

---

## Runtime Modules

External functions are called with `invoke` (bytecode) or normal call syntax (Pascal).

| Module | Description | Key Functions |
|--------|-------------|---------------|
| **io** | File I/O, RNG | `fopen`, `fclose`, `fread`, `fwrite`, `fseek`, `fprintf`, `feof`, `fgets`, `fputs`, `rand_number`, `seed_random` |
| **std** | Math, memory, system | `abs`, `sqrt`, `sin`, `cos`, `pow`, `malloc`, `free`, `memcpy`, `atoi`, `system`, `argc`, `argv` |
| **string** | String manipulation | `strlen`, `strcmp`, `strncpy`, `strncat`, `snprintf`, `strfind`, `substr` |
| **cstd** | ls-C SDK bridge | `cstd_time`, `cstd_clock_seconds`, `cstd_regex_match`, `cstd_dir_open`, `cstd_strtoll` |
| **sdl** | SDL3/SDL3_ttf graphics | Window, renderer, textures, events, audio, text rendering |

---

## Code Generation

### Native x86-64 Targets

| Platform | ABI | Notes |
|----------|-----|-------|
| **Linux** | System V | Default target. `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9` for args. |
| **macOS** | System V (Darwin) | Underscore-prefixed symbols, PIC relocations. |
| **Windows** | Win64 | `rcx`, `rdx`, `r8`, `r9` + shadow space. |

### Peephole Optimiser

Post-generation pass applies: redundant load elimination, dead store removal,
strength reduction (multiply/divide by powers of 2 -> shifts), and redundant
move elimination.

---

## Project Structure

```
MXVM/
├── CMakeLists.txt        # Build rules
├── LICENSE               # Apache-2.0
├── include/mxvm/         # Public headers
├── src/                  # VM + codegen implementation
├── modules/              # Built-in extension modules (io, std, string, sdl)
├── mxvm_src/             # Example .mxvm programs
└── docs/                 # HTML documentation
```

---

## Contributing

1. Fork the repo
2. Create a branch (`git checkout -b feature/foo`)
3. Commit your changes (`git commit -am "Add feature"`)
4. Push (`git push origin feature/foo`)
5. Open a Pull Request
