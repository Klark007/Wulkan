message("Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}; ${CMAKE_CXX_COMPILER}")
message(STATUS "Frontend: ${CMAKE_CXX_COMPILER_FRONTEND_VARIANT}")
set(CMAKE_CXX_EXTENSIONS OFF) # conform to standard

option(WULKAN_SAN "Use sanitizers (Debug Only)" OFF)

# clang-cl issues: https://gitlab.kitware.com/cmake/cmake/-/work_items/26430
# https://github.com/google/sanitizers/wiki/AddressSanitizerWindowsPort
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
	message(FATAL_ERROR "clang-cl is not supported due to ASan Linking issues.")
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    add_compile_options(
		/utf-8 # required for fmt
		/W4
		/sdl # security warnings are erros
		/MP  # multiprocess build

		/external:W1

		$<$<NOT:$<CONFIG:Debug>>:/Oi> # Enable intrinsic functions
		$<$<NOT:$<CONFIG:Debug>>:/Gy> # Enable function level linking 
	) 

	if(WULKAN_SAN) 
		add_compile_options(
			$<$<CONFIG:Debug>:/fsanitize=address> # asan in debug mode
		)
	endif()

	add_compile_definitions(
		_CONSOLE
	)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	add_compile_options(
		-Wall -Wextra -Wpedantic
		
		$<$<NOT:$<CONFIG:Debug>>:-ffunction-sections> # required for OPT REF equivalent / gc-sections
        $<$<NOT:$<CONFIG:Debug>>:-fdata-sections>    
	)

	if (WULKAN_SAN)
		add_compile_options(
			$<$<CONFIG:Debug>:-fsanitize=address,undefined>
			$<$<CONFIG:Debug>:-fno-omit-frame-pointer>
		)

		set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)  # subdirectories follow CMAKE_MSVC_RUNTIME_LIBRARY
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL") # Dont use -MDd on clang
	endif()
endif()

if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON) # Whole program optimizations; replaces GL
endif()

add_compile_definitions(
	$<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

set(EXT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external) # relative to current folder
set(IMGUI_DIR ${EXT_DIR}/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
	${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
)

file(GLOB_RECURSE WULKAN_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

file(GLOB_RECURSE WULKAN_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
)


add_executable(Wulkan 
	${WULKAN_SOURCES} ${WULKAN_HEADERS}
	
	${IMGUI_SOURCES}
)

set(TRACY_ENABLE ${WULKAN_TRACY} CACHE BOOL "" FORCE)
add_subdirectory(${EXT_DIR}/tracy SYSTEM)
target_link_libraries(Wulkan PRIVATE Tracy::TracyClient)

if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
	target_compile_options(Wulkan PRIVATE /Zi) # Generate Debug Info

	target_link_options(Wulkan PRIVATE /DEBUG

		$<$<CONFIG:Debug>:/INCREMENTAL:NO> # required by ASan
		$<$<NOT:$<CONFIG:Debug>>:/LTCG> # Whole program optimizations
		$<$<NOT:$<CONFIG:Debug>>:/OPT:ICF> # Enable COMDAT Folding
		$<$<NOT:$<CONFIG:Debug>>:/OPT:REF> # References
	)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	target_compile_options(Wulkan PRIVATE -g)
	target_link_options(Wulkan PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:-Wl,--icf=all>       # Wl means for linker; not for clang directly
        $<$<NOT:$<CONFIG:Debug>>:-Wl,--gc-sections>   
    )

	if (WULKAN_SAN)
		target_link_options(Wulkan PRIVATE
			$<$<CONFIG:Debug>:-fsanitize=address,undefined>
			$<$<CONFIG:Debug>:-shared-libsan>
		)
	endif()

endif()

target_include_directories(Wulkan PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/src/engine
)

# actual external libraries with lesser warn level
target_include_directories(Wulkan SYSTEM PRIVATE 
    ${Vulkan_INCLUDE_DIRS}
	${EXT_DIR}/include
	${EXT_DIR}/imgui
	${EXT_DIR}/vk-bootstrap # Maybe remove?
	${EXT_DIR}/Volk # maybe remove?
	${EXT_DIR} # Necessary for imgui_impl_vulkan include volk; looks for Volk/volk.h
)

# handle external libraries
set(TINYOBJLOADER_BUILD_C_LIBRARY OFF CACHE BOOL "" FORCE)
set(TINYOBJLOADER_C_ENABLE_FILE_IO OFF CACHE BOOL "" FORCE)
add_subdirectory(${EXT_DIR}/tinyobjloader SYSTEM)
target_link_libraries(Wulkan PRIVATE tinyobjloader)

add_library(stb INTERFACE) # no cmake support
target_include_directories(stb SYSTEM INTERFACE ${EXT_DIR}/stb)
target_link_libraries(Wulkan PRIVATE stb)

add_subdirectory(${EXT_DIR}/tph_poisson SYSTEM)
target_link_libraries(Wulkan PRIVATE thinks::tph_poisson)

add_library(tinyexr INTERFACE)
target_include_directories(tinyexr SYSTEM INTERFACE ${EXT_DIR}/tinyexr)
target_link_libraries(Wulkan PRIVATE tinyexr)

add_subdirectory(${EXT_DIR}/miniz SYSTEM)
target_link_libraries(Wulkan PRIVATE miniz)

add_subdirectory(${EXT_DIR}/rapidcsv SYSTEM)
target_link_libraries(Wulkan PRIVATE rapidcsv)

set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory(${EXT_DIR}/glm SYSTEM)
# potentially enable vector intrinsics
target_link_libraries(Wulkan PRIVATE glm)

add_subdirectory(${EXT_DIR}/VulkanMemoryAllocator SYSTEM)
target_link_libraries(Wulkan PRIVATE GPUOpen::VulkanMemoryAllocator)

add_subdirectory(${EXT_DIR}/vk-bootstrap SYSTEM)
target_link_libraries(Wulkan PRIVATE vk-bootstrap::vk-bootstrap)

add_subdirectory(${EXT_DIR}/volk SYSTEM)
target_link_libraries(Wulkan PRIVATE volk)

add_subdirectory(${EXT_DIR}/glfw SYSTEM)
target_link_libraries(Wulkan PRIVATE glfw)

set(FMT_MODULE OFF CACHE BOOL "" FORCE)
add_subdirectory(${EXT_DIR}/fmt SYSTEM)
target_link_libraries(Wulkan PRIVATE fmt)

add_subdirectory(${EXT_DIR}/spdlog SYSTEM)
target_link_libraries(Wulkan PRIVATE spdlog)

find_package(Vulkan REQUIRED)
target_link_libraries(Wulkan PRIVATE Vulkan::Vulkan)

target_precompile_headers(Wulkan PRIVATE 
    "$<$<COMPILE_LANGUAGE:CXX>:common.h>" # shouldn't be added to files that use C compiler
)

# copy asan dll if necessary
if (CMAKE_BUILD_TYPE STREQUAL "Debug" AND WULKAN_SAN) 
	if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
		cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH MSVC_BIN_DIR)
		cmake_path(APPEND MSVC_BIN_DIR clang_rt.asan_dynamic-x86_64.dll
				OUTPUT_VARIABLE ASAN_DLL)

		add_custom_command(TARGET Wulkan POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
				"${ASAN_DLL}" $<TARGET_FILE_DIR:Wulkan>)
	elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang") 
		execute_process(COMMAND ${CMAKE_CXX_COMPILER} --print-resource-dir
						OUTPUT_VARIABLE CLANG_RES_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
		cmake_path(APPEND CLANG_RES_DIR lib windows clang_rt.asan_dynamic-x86_64.dll
				OUTPUT_VARIABLE ASAN_DLL)

		add_custom_command(TARGET Wulkan POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
				"${ASAN_DLL}" $<TARGET_FILE_DIR:Wulkan>)
	endif()
endif()

# copy shaders and model to output path
add_custom_command(TARGET Wulkan POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/models $<TARGET_FILE_DIR:Wulkan>/models
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/textures $<TARGET_FILE_DIR:Wulkan>/textures
)

# compile shaders 
set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(SHADER_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")

find_program(GLSLC  glslc  HINTS $ENV{VULKAN_SDK}/Bin REQUIRED)
find_program(SLANGC slangc HINTS $ENV{VULKAN_SDK}/Bin REQUIRED)

file(GLOB_RECURSE SHADERS CONFIGURE_DEPENDS
    ${SHADER_DIR}/*.vert ${SHADER_DIR}/*.frag
    ${SHADER_DIR}/*.tesc ${SHADER_DIR}/*.tese
    ${SHADER_DIR}/*.comp ${SHADER_DIR}/*.slang
)

set(SPV_FILES "")
foreach(SHADER ${SHADERS})
    file(RELATIVE_PATH REL ${SHADER_DIR} ${SHADER})
	get_filename_component(REL_DIR ${REL} DIRECTORY)
    get_filename_component(NAME    ${SHADER} NAME_WLE)
    get_filename_component(EXT     ${SHADER} LAST_EXT)
	string(SUBSTRING ${EXT} 1 -1 STAGE)

	set(OUT_DIR ${SHADER_OUT_DIR}/${REL_DIR})
    # Debug -> name_dvert.spv, otherwise name_vert.spv (same naming as compile.bat)
    set(OUT ${OUT_DIR}/${NAME}_$<$<CONFIG:Debug>:d>${STAGE}.spv)

	if(STAGE STREQUAL "slang")
		set(SHADER_CMT "[Slang] Compiling: ${REL} to ${OUT}")
		set(SHADER_CMD ${SLANGC} ${SHADER} -target spirv $<IF:$<CONFIG:Debug>,-g,-O3> -o ${OUT})
	else()
		set(SHADER_CMT "[Glslc] Compiling: ${REL} to ${OUT}")
		set(SHADER_CMD ${GLSLC} ${SHADER} --target-env=vulkan1.3 $<IF:$<CONFIG:Debug>,-g,-O> -o ${OUT})
	endif()

	add_custom_command(
        OUTPUT ${OUT}											# produces out
        COMMAND ${CMAKE_COMMAND} -E make_directory ${OUT_DIR}   # create if not existant
        COMMAND ${SHADER_CMD}											# compiles shader
        DEPENDS ${SHADER}										# depending on shader file
		COMMENT ${SHADER_CMT}
        VERBATIM
    )
	list(APPEND SPV_FILES ${OUT})  
endforeach()

# depend on compiled files
add_custom_target(Shaders DEPENDS ${SPV_FILES})
add_dependencies(Wulkan Shaders)

# clang tidy target
option(WULKAN_CLANG_TIDY "Run clang-tidy during the build" OFF)
if(WULKAN_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE clang-tidy REQUIRED)
    set_target_properties(Wulkan PROPERTIES
        CXX_CLANG_TIDY "${CLANG_TIDY_EXE};--config-file=${CMAKE_CURRENT_SOURCE_DIR}/.clang-tidy")
	
	set_source_files_properties(${IMGUI_SOURCES} PROPERTIES SKIP_LINTING ON)
endif()

find_program(CLANG_TIDY_FIX_EXE clang-tidy
    HINTS "$ENV{ProgramFiles}/LLVM/bin")

if(CLANG_TIDY_FIX_EXE)
    add_custom_target(tidy-fix
        COMMAND ${CLANG_TIDY_FIX_EXE}
                -p ${CMAKE_BINARY_DIR}
                --config-file=${CMAKE_CURRENT_SOURCE_DIR}/.clang-tidy
                --fix --format-style=file
                ${WULKAN_SOURCES}
        COMMAND_EXPAND_LISTS
        USES_TERMINAL
        VERBATIM
    )
else()
    message(STATUS "clang-tidy not found, tidy-fix target disabled")
endif()