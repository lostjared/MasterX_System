# Pack each billboard's corner and stable particle ID into its OBJ position.
# Both graphics backends can then draw a whole field in one model call.
file(WRITE "${output}" "vn 0 0 1\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n")
set(batch "")
foreach(id RANGE 1 ${count})
    math(EXPR d "${id} * 4")
    math(EXPR c "${d} - 1")
    math(EXPR b "${d} - 2")
    math(EXPR a "${d} - 3")
    string(APPEND batch "v -1 -1 ${id}\nv 1 -1 ${id}\nv 1 1 ${id}\nv -1 1 ${id}\n"
        "f ${a}/1/1 ${b}/2/1 ${c}/3/1\nf ${a}/1/1 ${c}/3/1 ${d}/4/1\n")
    math(EXPR remainder "${id} % 128")
    if(remainder EQUAL 0)
        file(APPEND "${output}" "${batch}")
        set(batch "")
    endif()
endforeach()
file(APPEND "${output}" "${batch}")
