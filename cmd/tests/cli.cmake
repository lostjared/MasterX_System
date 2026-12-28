function(check_command script expected_status expected_output)
    execute_process(COMMAND "${CLI}" -c "${script}"
        RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
    if(NOT "${status}" STREQUAL "${expected_status}" OR NOT "${out}" STREQUAL "${expected_output}")
        message(FATAL_ERROR "MXCMD failed for [${script}] with status ${status}, stdout [${out}], stderr [${err}]")
    endif()
    if(ARGC GREATER 3 AND NOT err MATCHES "${ARGV3}")
        message(FATAL_ERROR "Unexpected diagnostic for [${script}]: [${err}]")
    endif()
endfunction()

check_command([=[
name = Ada
echo name
Ada = "Ada Lovelace"
let copy = Ada
echo copy
literal = "Ada"
echo literal
blank = ""
copy = blank
echo copy
]=] 0 "Ada\nAda Lovelace\nAda\n\n")
check_command("name =" 1 "" "Expected")
check_command("count = 2\ncount = count + 1\necho count" 0 "3.000000\n")
check_command([=[echo $(strfind 2 "abcabc" "bc")]=] 0 "4\n")
check_command([=[strfind 0.000000 "abc" "z"]=] 0 "-1")
check_command([=[strfindr "abcabc" "bc"]=] 0 "4")
check_command([=[strfindr 2 "abcabc" "bc"]=] 0 "1")
check_command([=[strfind 0 "abc"]=] 1 "Usage: strfind <start> <string> <search>\n")
check_command([=[strfindr "abc"]=] 1 "Usage: strfindr [start] <string> <search>\n")
check_command([=[strfind "bad" "abc" "a"]=] 1 "strfind: invalid start index\n")
check_command("list_new items\nlist_get items 0" 1 "" "out of range: 0 len: 0")
check_command("list_new items\nlist_add items first\nlist_get items -1" 1 "" "out of range: -1 len: 1")
check_command("list_new items\nlist_add items first\nlist_get items 0" 0 "first")
check_command("list_new items\nlist_add items first\nfor entry in items; do echo entry; done" 0 "first\n")
check_command("printf 'abc' | wc --c" 0 "       3 \n")
check_command("echo abc | wc --c" 0 "       4 \n")
check_command("debug_set greeting hello\necho greeting" 0 "Set Debug greeting to hello\nhello\n")
check_command("head --n abc" 1 "head: invalid number of lines: 'abc'\n")
check_command("tail --n abc" 1 "tail: invalid number of lines: 'abc'\n")

if(CMAKE_HOST_SYSTEM_NAME MATCHES "^(Darwin|Linux)$")
    check_command([=[exec "printf tail"]=] 0 "tail")
    check_command([=[echo $(exec "printf tail")]=] 0 "tail\n")
    check_command([=[exec "exit 7"]=] 7 "" "exit status 7")
    check_command([=[exec "kill -TERM $$"]=] 143 "" "exit status 143")
endif()

# Keep readline history local to the test directory.
set(work "${CMAKE_CURRENT_BINARY_DIR}/cli-test")
file(MAKE_DIRECTORY "${work}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "HOME=${work}" "${CLI}" -c "cd && pwd"
    RESULT_VARIABLE status OUTPUT_VARIABLE home ERROR_VARIABLE err OUTPUT_STRIP_TRAILING_WHITESPACE TIMEOUT 10)
file(TO_CMAKE_PATH "${home}" home)
if(NOT "${status}" STREQUAL "0" OR NOT "${home}" STREQUAL "${work}")
    message(FATAL_ERROR "cd did not select HOME. Directory [${home}], stderr [${err}]")
endif()
file(WRITE "${work}/partial.txt" "{\necho \"unfinished\"\n")
execute_process(COMMAND "${CLI}" WORKING_DIRECTORY "${work}"
    INPUT_FILE "${work}/partial.txt" RESULT_VARIABLE status
    OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT "${status}" STREQUAL "0" OR NOT err MATCHES "Unexpected end of input")
    message(FATAL_ERROR "Incomplete block produced [${out}] [${err}] with status ${status}")
endif()

check_command([=[echo '|' '>' ')']=] 0 "| > )\n")
check_command([=[x=Ada
echo $x "Hi ${x}" '$x']=] 0 "Ada Hi Ada $x\n")
check_command([=[x=6
y=x / 2
z=$x/2
echo y z]=] 0 "3.000000 3.000000\n")
check_command([=[false && echo wrong || echo $?]=] 0 "1\n")
check_command([=[echo hi | cat && echo good]=] 0 "hi\ngood\n")
check_command([=[true || echo wrong]=] 0 "")
check_command([=[false && echo wrong]=] 1 "")
check_command([=[unknown_command]=] 127 "Command not found: unknown_command\n")
check_command([=[x=outer
function fn(arg) begin
    local x=$arg
    echo $x
    return 7
end
fn inner || echo $? $x]=] 0 "inner\n7 outer\n")
check_command([=[for item in a b c d; do
    if test item = b; then continue; fi
    if test item = d; then break; fi
    echo $item
done]=] 0 "a\nc\n")
check_command([=[echo $(atoi '-42kg') $(atof '1.5e2x') $(strtol FF 16)]=] 0 "-42 150 255\n")
check_command([=[echo $(toupper 'Abc') $(tolower 'XYZ') $(strspn 'aab!' ab) $(strcspn 'abc:' ':')]=] 0 "ABC xyz 3 3\n")
check_command([=[echo $(isdigit '123') $(isalpha 'ab') $(isalnum 'a1') $(isspace ' ') $(isxdigit FF) $(isupper X) $(islower x) $(isdigit '')]=] 0 "1 1 1 1 1 1 1 0\n")
check_command([=[echo $(abs -3) $(sqrt 9) $(ceil 2.1) $(floor 2.9) $(round 2.5) $(pow 2 8) $(fmod 7 2)]=] 0 "3 3 3 2 3 256 1\n")
check_command([=[echo $(sin 0) $(cos 0) $(tan 0) $(log 1) $(log10 100) $(exp 0)]=] 0 "0 1 0 0 2 1\n")
check_command("sqrt -1" 1 "sqrt: math domain or range error\n")
check_command("fmod 1 0" 1 "fmod: math domain or range error\n")
check_command("atoi abc" 1 "atoi: expected an integer prefix in range\n")
check_command("strtol FF 1" 1 "strtol: base must be 0 or an integer from 2 to 36\n")
check_command("pow 2" 1 "pow: expected 2 arguments\n")
check_command([=[regex_replace "([a-z]+)" "<$1>" "one two"]=] 0 "<one> <two>")
if(HAS_PCRE2)
    check_command([=[regex_capture '(?<word>\w+)' word 'Hi all']=] 0 "Hi")
    check_command([=[regex_capture '(\d+)' 1 'id=42']=] 0 "42")
    check_command([=[regex_capture '(a)?b' 1 b]=] 0 "")
    check_command([=[regex_capture '(a)' 2 a]=] 1 "regex_capture: unknown capture group\n")
    check_command([=[regex_test '(?<=x)abc' xABC i]=] 0 "1")
    check_command([=[regex_test '^two$' 'one\ntwo' m]=] 0 "1")
    check_command([=[regex_test 'a . b' 'a\nb' sx]=] 0 "1")
    check_command([=[regex_test 'x' abc]=] 0 "0")
    check_command([=[regex_test x abc q]=] 1 "regex_test: unknown flag q\n")
    check_command([=[regex_findall '\d+' 'A12b34']=] 0 "12\n34\n")
    check_command([=[regex_count '(?=.)' abc]=] 0 "3")
    check_command([=[regex_count '' abc u]=] 0 "4")
    check_command([=[regex_sub '(\w+)' '[$1]' 'abc def' g]=] 0 "[abc] [def]")
    check_command([=[regex_sub '(?<n>\d+)' '${n}!' 'a12b34']=] 0 "a12!b34")
    execute_process(COMMAND "${CLI}" -c "regex_test '(' text"
        RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 5)
    if(NOT "${status}" STREQUAL "1" OR NOT out MATCHES "regex_test: pattern at byte")
        message(FATAL_ERROR "Malformed regex accepted [${out}] [${err}]")
    endif()
endif()

check_command([=[echo '=' // trailing comment
echo ok]=] 0 "=\nok\n")
check_command([=[for item in one two; do
    echo item
    break
done
n=1
while test n --lt 3; do
    echo n
    n++
    continue
done]=] 0 "one\n1.000000\n2.000000\n")
check_command([=[expr '0 && 1 || 1']=] 0 "1")
check_command([=[expr '1 || 1/0']=] 0 "1")
check_command([=[expr '1==2']=] 0 "0")
check_command([=[expr '1+2 3']=] 1 "" "Unexpected trailing token")
check_command([=[expr '2147483647+1']=] 1 "" "Integer overflow")
if(HAS_PCRE2)
    check_command([=[pattern='\d+'
regex_count pattern '12ab34']=] 0 "2")
endif()

check_command([=[x=8
y=2
z=$x/$y
echo z]=] 0 "4.000000\n")
check_command([=[value=$(sqrt -1) || echo $?]=] 0 "1\n")
if(HAS_PCRE2)
    check_command([=[group=1
regex_capture '(ab)' group ab]=] 0 "ab")
endif()

check_command([=[counter=1
first=counter++
second=++counter
echo counter first second]=] 0 "3.000000 1.000000 3.000000\n")

# Help must reflect the current session and optional commands in this build.
execute_process(COMMAND "${CLI}" -c [=[function greet(name) begin
    echo name
end
help]=] RESULT_VARIABLE status OUTPUT_VARIABLE guide ERROR_VARIABLE err TIMEOUT 10)
if(NOT status EQUAL 0 OR NOT guide MATCHES "  greet[ \n]" OR NOT guide MATCHES "  help[ \n]"
   OR NOT guide MATCHES "cmd scripts/def.mxcmd" OR NOT guide MATCHES "mxcmd-cli --check")
    message(FATAL_ERROR "Incomplete shell help [${guide}] [${err}]")
endif()
if((HAS_PCRE2 AND NOT guide MATCHES "regex_capture") OR (NOT HAS_PCRE2 AND guide MATCHES "regex_capture"))
    message(FATAL_ERROR "Help does not match PCRE2 availability")
endif()
execute_process(COMMAND "${CLI}" -c "help commands" RESULT_VARIABLE status
    OUTPUT_VARIABLE names ERROR_VARIABLE err TIMEOUT 10)
if(NOT status EQUAL 0 OR NOT names MATCHES "  echo[ \n]" OR names MATCHES "mxcmd-cli")
    message(FATAL_ERROR "Unexpected command listing [${names}] [${err}]")
endif()
execute_process(COMMAND "${CLI}" -c "help scripts" RESULT_VARIABLE status
    OUTPUT_VARIABLE scripts ERROR_VARIABLE err TIMEOUT 10)
if(NOT status EQUAL 0 OR NOT scripts MATCHES "cmd hello.mxcmd Ada" OR scripts MATCHES "Available MXCMD commands")
    message(FATAL_ERROR "Unexpected script help [${scripts}] [${err}]")
endif()
check_command("help cmd" 0 "${scripts}")
check_command("help unknown" 1 "Usage: help [commands|scripts|cmd]\n")
file(WRITE "${work}/hello.mxcmd" [=[echo "Hello, $1!"]=])
check_command([=[cmd cli-test/hello.mxcmd Ada]=] 0 "Hello, Ada!\n")
