# Applies the project's warning policy to a target. Third-party code is never
# compiled with these flags.
function(ocean_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor
            -Wcast-align -Wunused -Woverloaded-virtual -Wnull-dereference
            -Wdouble-promotion -Wimplicit-fallthrough
            -Wno-missing-field-initializers) # Vulkan idiom: VkFoo info{VK_STRUCTURE_TYPE_FOO}
    endif()
endfunction()
