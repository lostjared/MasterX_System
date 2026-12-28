# MXVM -- Virtual Machine, Compiler & Code Generator

**MXVM** is a custom virtual machine and compiler suite written in modern C++20.
It provides a RISC-style bytecode language with an interpreter, a Pascal-subset
compiler frontend, an optional [ls-C frontend](#ls-c-frontend), and native x86-64 code generators targeting Linux (System V ABI),
macOS (Darwin), and Windows (Win64), plus an experimental Darwin ARM64
backend selected with `--target macos-arm`.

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
`sdl`, and `mxvk` modules. Existing module declarations, bytecode, and native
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

Use `int main(void)` or `void main(void)`. An integer result becomes the MXVM
exit status. The frontend supports typed functions and recursion, global and
local declarations, typedefs, enums, arrays, structs, object pointers, scalar
expressions, loops, switch fall-through and conditional expressions.

Current limits

- Functions must be defined in the translation unit. Interactive input and
  native ls-C imports are unsupported.
- `lsprintf` requires a literal format. It supports integer and floating
  conversions, `%c`, plain `%s`, and `%%`. Literal field widths and precisions
  are limited to 2048. Dynamic widths, `%p` and `%n` are rejected.
- MXVM uses binary64 for floating computation and signed 64-bit integer
  operations. Float rounding, overflow, and conversions at the unsigned
  64-bit boundary can differ from ls-C. Runtime unsigned division and
  remainder with operands above `INT64_MAX` exit with status 1.
- The generated program uses one 64-bit slot per logical byte of object
  storage, with a limit of 1,048,576 slots including globals and active
  frames. Recursive calls can save up to 4096 temporary values in total.
  Direct array subscripts and storage offsets have bounds checks. Aliased
  pointers lack the interpreter's per-object lifetime and bounds checks.
  Uninitialized locals start at zero.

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
