# Compiles GLSL shaders to SPIR-V at build time with glslang. Include
# dependencies are tracked through depfiles, so editing a .glsl header rebuilds
# every shader that includes it.
function(ocean_add_shaders target shader_dir)
    file(GLOB shader_sources CONFIGURE_DEPENDS
        ${shader_dir}/*.vert ${shader_dir}/*.frag ${shader_dir}/*.comp)

    set(extra_flags "")
    if(OCEAN_SHADER_DEBUG_INFO)
        list(APPEND extra_flags -g)
    endif()

    set(outputs "")
    foreach(src ${shader_sources})
        get_filename_component(name ${src} NAME)
        set(out ${OCEAN_SHADER_OUTPUT_DIR}/${name}.spv)
        add_custom_command(
            OUTPUT ${out}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${OCEAN_SHADER_OUTPUT_DIR}
            COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.3
                    -I${shader_dir}/include ${extra_flags}
                    --depfile ${out}.d -o ${out} ${src}
            DEPENDS ${src} glslang-standalone
            DEPFILE ${out}.d
            COMMENT "Compiling shader ${name}"
            VERBATIM)
        list(APPEND outputs ${out})
    endforeach()

    add_custom_target(${target} DEPENDS ${outputs})
endfunction()
