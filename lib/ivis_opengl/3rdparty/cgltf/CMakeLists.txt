cmake_minimum_required (VERSION 3.16...3.31)

# cgltf - glTF 2.0 loader (MIT), unmodified drop-in copy (github.com/jkuhlmann/cgltf)
# Collapse Protocol (12.12.2026): .glb is the model format (moving away from PIE)
add_library(cgltf STATIC "cgltf.h" "cgltf.c")
set_property(TARGET cgltf PROPERTY FOLDER "3rdparty")
target_include_directories(cgltf PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
	target_compile_definitions(cgltf PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
	# upstream is warning-clean under its own settings but not under ours
	target_compile_options(cgltf PRIVATE -w)
endif()
