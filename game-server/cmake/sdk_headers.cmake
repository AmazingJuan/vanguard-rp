# The SDK's anim.hpp builds two tables and two sets of some 1900 animation names in every file that
# includes it: about 9 of the 11 seconds each one took to compile, and the same names in memory once
# per file. We compile against a copy of the headers where the tables are constants and the sets are
# built the first time someone asks. The submodule itself is not touched.
set(SDK_HEADERS ${CMAKE_CURRENT_BINARY_DIR}/sdk-include)
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/sdk/include/ DESTINATION ${SDK_HEADERS})
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/sdk/include/anim.hpp ANIM)

function(replace_once from to)
    string(FIND "${ANIM}" "${from}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "anim.hpp of the SDK changed, review cmake/sdk_headers.cmake: ${from}")
    endif()
    string(REPLACE "${from}" "${to}" ANIM "${ANIM}")
    set(ANIM "${ANIM}" PARENT_SCOPE)
endfunction()

replace_once("static StringView AnimationNames[]" "inline constexpr StringView AnimationNames[]")
replace_once("static StringView AnimLibs[]" "inline constexpr StringView AnimLibs[]")
replace_once("static struct AnimationLookup" "struct AnimationLookup")
replace_once("} AnimationNamesLookup;" "};")
replace_once("AnimationNamesLookup.valid" "AnimationLookup::get().valid")
replace_once("static struct AnimationLibraryLookup" "struct AnimationLibraryLookup")
replace_once("} AnimationLibraryLookup;" "};")
replace_once("AnimationLibraryLookup.valid" "AnimationLibraryLookup::get().valid")
foreach(set AnimationLookup AnimationLibraryLookup)
    replace_once("	${set}()\n" "	static const ${set}& get()\n	{\n		static const ${set} once;\n		return once;\n	}\n\n	${set}()\n")
endforeach()
file(WRITE ${SDK_HEADERS}/anim.hpp "${ANIM}")

get_target_property(SDK_INCLUDES OMP-SDK INTERFACE_INCLUDE_DIRECTORIES)
string(REPLACE "${CMAKE_CURRENT_SOURCE_DIR}/sdk/include" "${SDK_HEADERS}" SDK_INCLUDES_PATCHED "${SDK_INCLUDES}")
if(SDK_INCLUDES_PATCHED STREQUAL SDK_INCLUDES)
    message(FATAL_ERROR "the SDK's include directory moved, review cmake/sdk_headers.cmake: ${SDK_INCLUDES}")
endif()
set_target_properties(OMP-SDK PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${SDK_INCLUDES_PATCHED}")
