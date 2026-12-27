# One triangle per star or cone segment. The vertex shaders use Z as an
# instance number so both renderers can submit each effect in a single draw.
function(make_triangles name count)
    set(mesh "")
    foreach(i RANGE 1 ${count})
        math(EXPR a "3 * ${i} - 2")
        math(EXPR b "${a} + 1")
        math(EXPR c "${a} + 2")
        string(APPEND mesh "v 0 0 ${i}\nv 1 0 ${i}\nv 0 1 ${i}\nf ${a} ${b} ${c}\n")
    endforeach()
    file(WRITE "data/${name}.obj" "${mesh}")
endfunction()

make_triangles(stars 22000)
make_triangles(flame 80)
make_triangles(explosion 1200)
