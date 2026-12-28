# MXCMD - Shell Interpreter / Console for MX2

![image](https://github.com/user-attachments/assets/d6662a16-7b34-4272-a069-ace2a9eb766e)
![Screenshot 2025-05-01 202552](https://github.com/user-attachments/assets/20d28250-a13d-4de6-91a3-8bcc47d445fc)

Online guide: https://lostsidedead.biz/mxcmd

Visualizer/Code Formatter: https://lostsidedead.biz/debug

# MXCMD Shell Interpreter

MXCMD v1.12 is a lightweight shell scripting language and command-line interpreter for Windows x64 (MSYS2/MinGW-w64), Linux, macOS, and BSD. This guide provides an overview of supported commands, control flow constructs, and expressions & syntax.

# TODO:

Create a Shared Library / module for MX2 to run in the interpreter as standalone instead of using MXCMD in the embedded terminal

# Issues:

In the embdded termianal,  commands run single threaded in the foreground thread, I need to make them run
in a background thread so the foreground thread doesn't lock up when in a loop or processing a script.


## How to build from source

From the MasterX_System repository root, use CMake and a C++20 compiler.
Readline is optional. The interactive shell uses standard input when it is
unavailable. CMake looks for the 8-bit PCRE2 development library by default.
Install it before configuring to enable [Perl-compatible regular expressions](#perl-compatible-regular-expressions).
Use `-DMXCMD_PCRE2=OFF` to skip detection.

```bash
cmake -S cmd -B build/mxcmd -DCMD=ON
cmake --build build/mxcmd
ctest --test-dir build/mxcmd --output-on-failure
./build/mxcmd/mxcmd-cli
```

### macOS

With CMake, the Xcode command line tools, and Homebrew GNU Readline installed,
run these commands from the MasterX_System repository root.

```bash
cmake -S cmd -B build/mxcmd -DCMD=ON -DCMAKE_PREFIX_PATH="$(brew --prefix readline)"
cmake --build build/mxcmd
ctest --test-dir build/mxcmd --output-on-failure
./build/mxcmd/mxcmd-cli
```

The `exec` command uses `openpty` from `<util.h>` on macOS and `<pty.h>` on Linux.

## SDL3 app module

Install SDL3 and SDL3_ttf 3.2 or later. The module and CLI share the
interpreter library. The separate GUI console remains optional and uses SDL2.

```bash
cmake -S cmd -B build/mxcmd -DCMD=ON -DMXCMD_BUILD_SDL=ON
cmake --build build/mxcmd
ctest --test-dir build/mxcmd --output-on-failure
```

With the desktop build, `cmake -S system -B build/desktop -DWITH_MXCMD=ON`
adds the CLI and SDL3 module. The default is `OFF`. See the [desktop
build instructions](../README.md) for dependencies. On Linux, to run an
app directly from the standalone build tree, use

```bash
LD_LIBRARY_PATH="$PWD/build/mxcmd:$LD_LIBRARY_PATH" ./build/mxcmd/mxcmd-cli cmd/modules/sdl/bounce.mxcmd
```

## Installed examples

The MasterX build helpers enable MXCMD by default. The installed CLI is
`bin/mxcmd-cli` (`bin/mxcmd-cli.exe` on Windows). The mXTerm ls-C prompt
accepts `mxcmd` to start the interpreter. Type `help` for the available
commands or `help scripts` for a sample script. From a regular shell in the installation
directory, try `mxcmd-cli scripts/def.mxcmd` or `mxcmd-cli scripts/sdl/bounce.mxcmd`.
The second example requires the SDL3 app module. Keep the SDL scripts and
their `res` directory together. A macOS app bundle places the examples
under `Contents/Resources/scripts`.

# Command Line Arguments for mxcmd-cli

The following table describes the available command line arguments:

| Option                               | Description               |
|--------------------------------------|---------------------------|
| `-h`, `--help`                       | Display help message      |
| `-v`, `--version`                    | Display version           |
| `-n`, `--check`                      | Parse a script, stdin or command without running it |
| `-i`, `--stdin`                      | stdin input               |
| `-d`, `--debug`                      | debug output              |
| `-s`, `--syntax`                     | debug syntax highlight    |
| `-t`, `--tokens`                     | debug tokens              |
| `-c <value>`, `--command <value>`    | command                   |


Run `mxcmd-cli path/to/script.mxcmd first "two words" --flag`. Options
after the file name or `-c` command are script arguments. A file starts
in its parent directory. Nested `cmd` calls share the current directory
and restore the caller's arguments when they finish.

## Table of Contents

- [C standard library commands](#c-standard-library-commands)
- [Perl-compatible regular expressions](#perl-compatible-regular-expressions)
- [Supported Commands](#supported-commands)
- [Control Flow Constructs](#control-flow-constructs)
- [Expressions & Syntax](#expressions--syntax)
- [How to Build from Source](#how-to-build-from-source)

---

## Control Flow Constructs

### If Statements
```bash
if <condition> then
    <statements>
[elif <condition> then
    <statements>]...
[else
    <statements>]
fi
```

### While Loops
```bash
while <condition> do
    <statements>
done
```

### For Loops
```bash
for <var> in <val1> <val2> ... do
    <statements>
done
```

### Break & Continue
Use `break` to exit loops and `continue` to skip to the next iteration.

### Functions and locals

`function name(parameters) begin ... end` is an alias for `define`.
Parameters and `local` assignments restore their previous bindings on
return. Ordinary assignments still update the shared script environment.
A `local` declaration outside a function is an error.

```bash
name = outer
function greet(person) begin
    local name = $person
    echo "Hello $name"
    return 0
end
greet Ada
echo $name    # outer
```

### Return
Use `return <expression>` to exit a user-defined command with a status.

## Expressions & Syntax

### Literals
- Numbers: `42`, `3.14`
- Quote strings with spaces, reserved words like `end`, or shell operators.

### Variables & Assignment
When assigning a single bare word, MXCMD uses the value of an existing variable
with that name, even if its value is empty. An undefined word becomes literal
text. Earlier versions assigned an empty string in that case. Use `""` to
assign an empty string explicitly. Quotes force a literal even when a variable
has the same name.

```bash
name = Ada
echo name          # Ada
Ada = "Ada Lovelace"
name = Ada
echo name          # Ada Lovelace
name = "Ada"
echo name          # Ada
```

```bash
<var_name> = <expression>
--<var_name>    # decrement
```

### Shell expansion

Use `$name` or `${name}` alone or inside double quotes. Single quotes
suppress dollar expansion. An unset `$name` expands to empty text.
Bare variable names, `%{name}` in stored values and `$(command)` still
work. Expanded arguments stay together even if they contain spaces.

| Expansion | Value |
|---|---|
| `$0` | Script name as supplied, or CLI executable in command mode |
| `$1`, `$2`, ... | One-based script arguments. Missing arguments yield empty text. |
| `$#` | Number of script arguments |
| `$?` | Last command's exit status |

### Filename patterns

In command arguments and `for` lists, an unquoted `*` matches zero or
more characters within one filename. MXCMD expands each pattern after
variable expansion, using the current directory when the command runs.
Each match becomes one argument, even if the filename contains spaces.

```bash
ls *.txt
cat reports/*/summary*.txt
for file in *.mxcmd; do
    echo "$file"
done
pattern='*.log'
echo $pattern
echo "$pattern"
```

Matches are sorted by path. The first `echo` lists matching logs and the
second prints the literal `*.log`. If nothing matches, the pattern stays
unchanged. Quote a pattern or write `\*` to print a literal star. Quote
regular expressions containing stars too.

- `*` skips names beginning with a dot. Use `.*` to include those names.
- `*/` matches directories. Use a star at each level to match nested paths.
  Repeated stars do not enable recursive search.
- A redirection such as `cat < report*.txt` fails if several paths match.
- Only `*` is a wildcard. The `exec` command leaves expansion to the host shell.
- In arithmetic expressions such as `total = price * count`, `*` still multiplies.

### Operators
- Arithmetic: `+`, `-`, `*`, `/`, `%`
- Unary: prefix `-`, `++`, `--`; postfix `++`, `--`

### Pipelines & Redirection
- Pipeline: `cmd1 | cmd2 | cmd3`
- Redirect output: `cmd > file`, `cmd >> file`
- Redirect input: `cmd < file`

### Logical Operators
`true` succeeds with status 0 and `false` fails with status 1. Both are
silent. `a && b` runs `b` on success. `a || b` runs it on failure.
Pipelines bind first, then `&&` and `||` run left to right. Conditions can
handle failures even when early termination is enabled. Use `set +e` to
continue after failures and `set -e` to restore early termination.
```bash
pwd && pwd
ls || pwd
```
# Supported Commands

Simple paths such as `./data.txt`, `../src` and `/tmp` can be unquoted. Quote paths with spaces and ambiguous arithmetic such as `"a/b"` in assignments.

### Jump to:
- [help](#help)
- [exec](#exec)
- [argv](#argv)
- [exit](#exit)
- [echo](#echo)
- [cat](#cat)
- [grep](#grep)
- [print](#print)
- [cd](#cd)
- [list (ls)](#list-ls)
- [sort](#sort)
- [find](#find)
- [pwd](#pwd)
- [mkdir](#mkdir)
- [cp](#cp)
- [mv](#mv)
- [touch](#touch)
- [head](#head)
- [tail](#tail)
- [wc](#wc)
- [sed](#sed)
- [printf](#printf)
- [test](#test)
- [cmd](#cmd)
- [visual](#visual)
- [at](#at)
- [len](#len)
- [index](#index)
- [strlen](#strlen)
- [strfind](#strfind)
- [strfindr](#strfindr)
- [strtok](#strtok)
- [extern](#extern)
- [List Management Commands](#list-management-commands)
- [rand](#rand)
- [expr](#expr)
- [cmdlist](#cmdlist)
- [Debug Commands](#debug-commands)
- [getline](#getline)
- [regex_match](#regex_match)
- [regex_replace](#regex_replace)
- [regex_search](#regex_search)
- [regex_split](#regex_split)
- [tokenize](#tokenize)

---

### help
Type `help` for the current command list, script instructions, and examples.
The list includes commands from loaded libraries, functions you define, and
optional commands available in this build.

```bash
help
help commands
help scripts
```

`help commands` shows just the command list. `help scripts` (also `help cmd`)
explains script arguments and working directories. From your system shell,
run `mxcmd-cli -c help` to see the guide or `mxcmd-cli --help` for CLI options.

---

### exec
Execute shell command.

#### Usage
```bash
exec "ls"
```

---

### argv
Access command line arguments.

#### Usage
```bash
argv index
argv "length"
argv "all"
```

---

### exit
Terminate the shell immediately.

#### Usage
```bash
exit
```

---

### echo
Prints its arguments to standard output, expanding any variables.

#### Usage
```bash
echo [ARG]...
```

#### Arguments
- Any number of words or variables (`VAR`).

---

### cat
Concatenates and displays file contents, or reads from standard input if no files are specified.

#### Usage
```bash
cat [FILE]...
```

---

### grep
Searches input or files for lines matching a pattern, optionally using regular expressions.

#### Usage
```bash
grep [--r|--e] PATTERN [FILE]...
```

#### Options
- `--r` or `--e`: enable extended regex matching.

---

### print
Prints each argument on its own line; can convert values to integers.

#### Usage
```bash
print [--i|--f] ARG...
```

---

### cd
Change the current directory. With no argument, use `HOME` or the Windows `USERPROFILE` fallback. `cd -` returns to the previous directory.

#### Usage
```bash
cd [DIR]
```

---

### list (ls)
List each file or the contents of each directory. With no arguments, list the current directory.

#### Usage
```bash
ls [PATH]...
```

---

### sort
Sorts lines of text from files or standard input.

#### Usage
```bash
sort [FILE]...
```

---

### find
Recursively search a directory tree for filenames containing a given pattern.

#### Usage
```bash
find PATH PATTERN
```

---

### pwd
Print the current working directory.

#### Usage
```bash
pwd
```

---

### mkdir
Create new directories.

#### Usage
```bash
mkdir [--p] DIR...
```

#### Options
- `--p`: create parent directories as needed.

---

### cp
Copy files or directories. With multiple sources, the destination must be an existing directory.

#### Usage
```bash
cp [--r] SOURCE... DEST
```

---

### mv
Rename or move files and directories. With multiple sources, the destination must be an existing directory.

#### Usage
```bash
mv SOURCE... DEST
```

---

### touch
Update file timestamps or create files if they do not exist.

#### Usage
```bash
touch FILE...
```

---

### head
Display the first part of files or input.

#### Usage
```bash
head [--n N] [FILE]...
```

---

### tail
Display the last part of files or input.

#### Usage
```bash
tail [--n N] [FILE]...
```

---

### wc
Count lines, words, and characters in files or input.

#### Usage
```bash
wc [--l] [--w] [--c] [FILE]...
```

---

### sed
Perform basic stream editing via substitution expressions.

#### Usage
```bash
sed [options] 's/pattern/replacement/[g]' [FILE]
```

#### Options
- `-n`: suppress automatic printing.
- `-i`: edit files in place.

---

### printf
Formatted printing, similar to C's `printf`.

#### Usage
```bash
printf FORMAT [ARG]...
```

---

### test
Evaluate conditional expressions, returning status 0 for true, non-zero for false.

#### Usage
```bash
test ARG...
```

---

### cmd
Run a script in the current MXCMD session. Paths are relative to the
current working directory. Quote filenames and arguments that contain spaces.

```bash
cmd scripts/def.mxcmd
cmd "my script.mxcmd" first "two words"
```

Inside the script, `$0` is the script name, `$1` and `$2` are the first two
arguments, and `$#` is the argument count. The caller's arguments are
restored when the script finishes.

---

### visual
Render a scripts AST as HTML.

#### Usage
```bash
visual SCRIPT_FILE OUTPUT_HTML
```

---

### at
Extract an element by index from a newline-separated list.

#### Usage
```bash
at LIST INDEX
```

---

### len
Count items in a list, either by lines or words.

#### Usage
```bash
len LIST
```

---

### index
Extract a substring by start position and length.

#### Usage
```bash
index STRING START LENGTH
```

---

### strlen
Get the length of a string.

#### Usage
```bash
strlen STRING
```

---

### strfind
Find the position of a substring within a string.

#### Usage
```bash
strfind START STRING SEARCH
```

---

### strfindr
Find the position of a substring within a string, searching from the right (end of string).

#### Usage
```bash
strfindr [START] STRING SEARCH
```

Omit `START` to search from the end. An explicit zero-based `START` limits
the last possible match position. Both search commands return `-1` on a miss.

---

### strtok
Split a string into tokens using a delimiter and return the result as a newline-separated list.

#### Usage
```bash
strtok STRING DELIMITER
```

---

### extern
Register an external function from a shared library as a command.

#### Usage
```bash
extern LIBRARY FUNCTION COMMAND_NAME
```

#### Example
```bash
extern "math" "add_numbers" "add"
```

---

### List Management Commands

- **list_new**: `list_new NAME`  Create a new list  
- **list_add**: `list_add NAME VALUE`  Add a value to a list  
- **list_remove**: `list_remove NAME INDEX`  INDEX  Remove an item at specified index
- **list_get**: `list_get NAME INDEX`  Get an item at specified index
- **list_set**: `list_set NAME INDEX VALUE`  Set an item at specified index
- **list_clear**: `list_clear NAME`  Clear a specific list
- **list_clearall**: `list_clearall`  Clear all lists
- **list_exists**: `list_exists NAME`  Check if a list exists
- **list_init**: `list_init NAME VALUE SIZE`  Initialize a list with a value repeated SIZE times
- **list_len**: `list_len NAME`  Get the length of a list
- **list_tokens**: `list_tokens NAME`  Display all values in a list, one per line
- **list_sort**: `list_sort NAME`  Sort a list in ascending order
- **list_reverse**: `list_reverse NAME`  Reverse the order of elements in a list
- **list_shuffle**: `list_shuffle NAME`  Randomly shuffle the elements of a list
- **list_copy**: `list_copy SOURCE DEST`  Copy a list to a new list
- **list_pop**: `list_pop NAME`  Remove and return the last element of a list
- **list_concat**: `list_concat LIST1 LIST2`  Concatenate the second list to the first

---

### rand
Generate a random number between MIN and MAX (inclusive).

#### Usage
```bash
rand MIN MAX
```

---

### expr
Evaluate an expression and return the result. Supports arithmetic, comparison, and logical operations.

#### Usage
```bash
expr EXPRESSION
```

---

### cmdlist
List registered commands grouped by type and source. `debug_cmd` is an alias.

#### Usage
```bash
cmdlist
```

---

### Debug Commands

- **debug_set**: `debug_set <VAR> <VAL>`  Set a debug variable.
- **debug_get**: `debug_get <VAR>`  Get a debug variable.
- **debug_list**: `debug_list`  List debug variables.
- **debug_clear**: `debug_clear <VAR>`  Clear a debug variable.
- **debug_clearall**: `debug_clearall`  Clear all debug variables.
- **dump**: `dump FILENAME`  Dump variable table to a file.

---

### getline
Read a line from standard input.

#### Usage
```bash
getline variable
```

---


### C standard library commands

These commands print their result without a trailing newline. Use
`value = $(sqrt 81)` to store it or `echo $(sqrt 81)` to print a line.
They return status 0 on a valid call, including when the result is zero.
Wrong argument counts, invalid numbers, overflow, and math domain errors
produce a diagnostic and status 1.

#### Numbers and strings

| Command | Behavior | Example | Result |
|---|---|---|---|
| `atoi text` | Read a signed decimal integer prefix. | `atoi '-42kg'` | `-42` |
| `atof text` | Read a floating-point prefix, including scientific notation. | `atof '1.5e2ms'` | `150` |
| `strtol text base` | Read a signed integer prefix in base 2 through 36. Base 0 detects decimal, leading-zero octal and `0x` hex. | `strtol 'FF' 16` | `255` |
| `toupper text` | Convert lowercase letters to uppercase. | `toupper 'Ada'` | `ADA` |
| `tolower text` | Convert uppercase letters to lowercase. | `tolower 'Ada'` | `ada` |
| `strspn text accepted` | Count leading bytes in the accepted set. | `strspn 'aab!' 'ab'` | `3` |
| `strcspn text rejected` | Count leading bytes outside the rejected set. | `strcspn 'abc:xyz' ':'` | `3` |

Conversions skip leading whitespace and require a valid prefix. Integer
conversions use signed 64-bit values. Quote numeric strings to preserve
their spelling, especially leading zeros. Case conversion and classification
work on bytes using the C locale. Each predicate prints `1` if the input is
nonempty and **every** byte passes the test, or `0` otherwise.

| Command | Test | Example | Result |
|---|---|---|---|
| `isdigit text` | Decimal digits | `isdigit '042'` | `1` |
| `isalpha text` | Letters | `isalpha 'Ada'` | `1` |
| `isalnum text` | Letters or digits | `isalnum 'abc9'` | `1` |
| `isspace text` | Whitespace | `isspace ' \t'` | `1` |
| `isxdigit text` | Hexadecimal digits | `isxdigit 'FF00'` | `1` |
| `isupper text` | Uppercase letters | `isupper 'ABC'` | `1` |
| `islower text` | Lowercase letters | `islower 'abc1'` | `0` |

#### Math

Math commands use finite double-precision numbers. Trigonometric arguments
are in radians. Quote scientific notation, for example `sqrt '1e4'`.

| Command | Behavior | Example | Result |
|---|---|---|---|
| `abs x` | Absolute value, including fractions | `abs -3.5` | `3.5` |
| `sqrt x` | Square root for nonnegative x | `sqrt 81` | `9` |
| `ceil x` | Round up | `ceil 2.1` | `3` |
| `floor x` | Round down | `floor 2.9` | `2` |
| `round x` | Round to the nearest integer, ties away from zero | `round -2.5` | `-3` |
| `pow x y` | Raise x to the power y | `pow 2 8` | `256` |
| `fmod x y` | Floating-point remainder with the sign of x. Requires nonzero y. | `fmod 7.5 2` | `1.5` |
| `sin x` | Sine | `sin 0` | `0` |
| `cos x` | Cosine | `cos 0` | `1` |
| `tan x` | Tangent | `tan 0` | `0` |
| `log x` | Natural logarithm of positive x | `log 1` | `0` |
| `log10 x` | Base-ten logarithm of positive x | `log10 100` | `2` |
| `exp x` | Raise e to the power x | `exp 0` | `1` |

### Perl-compatible regular expressions

The following five commands are available when built with PCRE2. Use
`cmdlist` to check availability. The original `regex_match`, `regex_search`,
`regex_replace` and `regex_split` always use the C++ ECMAScript grammar.
`regex_replace` still replaces all matches and accepts `"$1"` as a capture.

Pass the pattern directly, without Perl's slash delimiters. Single quotes
keep dollar signs literal. MXCMD still recognizes `\n`, `\t`, `\r`, escaped
quotes and `\\` in single quotes. Use `'\d+'` for a sequence of digits.
Use the final optional flags string to combine `i` (ignore case), `m`
(line anchors), `s` (dot matches newlines), `x` (extended whitespace and
comments) and `u` (UTF-8 with Unicode character properties). Only `regex_sub`
also accepts `g` (global replacement).

| Command | Behavior | Example | Result |
|---|---|---|---|
| `regex_test pattern text [flags]` | Print `1` if a match exists anywhere, else `0`. | `regex_test '(?<=id:)\d+' 'ID:42' i` | `1` |
| `regex_capture pattern group text [flags]` | Extract the first match's numbered or named group. Group 0 is the full match. Missing matches and unmatched optional groups yield empty text. | `regex_capture '(?<id>\d+)' 'id' 'uid=42'` | `42` |
| `regex_findall pattern text [flags]` | Print each non-overlapping match on its own line. No matches produce no output. | `regex_findall '\d+' 'a12b34'` | `12` and `34` on separate lines |
| `regex_count pattern text [flags]` | Count non-overlapping matches, including zero-length matches. | `regex_count '(?=ana)' 'banana'` | `2` |
| `regex_sub pattern replacement text [flags]` | Replace the first match or use `g` for all matches. Use `$1`, `${name}` and `$$` for a numbered group, named group and literal dollar. | `regex_sub '(\d+)' '[$1]' 'a12b34' g` | `a[12]b[34]` |

A valid search that finds nothing returns status 0. Test the printed value
in a condition. Invalid patterns, group names or flags produce status 1.
For example, this script prints `ADA` and `user=Ada id=0xFF`.

```bash
line = 'user=Ada id=255'
if test $(regex_test '\bid=\d+' $line) --eq 1
then
    who = $(regex_capture 'user=(?<name>\w+)' 'name' $line)
    echo $(toupper $who)
    echo $(regex_sub 'id=\d+' 'id=0xFF' $line)
fi
```

### regex_match
Check if a string fully matches a regular expression pattern.

#### Usage
```bash
regex_match PATTERN STRING
```

---

### regex_replace
Replace parts of a string that match a regular expression pattern.

#### Usage
```bash
regex_replace PATTERN REPLACEMENT STRING
```

---

### regex_search
Search for matches of a regular expression pattern within a string.

#### Usage
```bash
regex_search PATTERN STRING
```

---

### regex_split
Split a string using a regular expression pattern as the delimiter.

#### Usage
```bash
regex_split PATTERN "a,b,c"
```

---

### tokenize
Split a MXCMD command or program into tokens using the built in Scanner/Lexer

#### Usage
```bash
tokenize filename
```

