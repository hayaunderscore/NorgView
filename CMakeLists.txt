cmake_minimum_required(VERSION 3.12)
include(cmake/CPM.cmake)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5) # Fuck you

option(ENABLE_ASAN "Enable AddressSanitizer" OFF)

project(norgview VERSION "1.0" LANGUAGES C CXX)

# Make sure to set *a* cache here, otherwise PATCHES will fetch and patch, meaning itll fail
set(CPM_SOURCE_CACHE "${CMAKE_CURRENT_BINARY_DIR}/.cpm-cache")

# raylib
CPMAddPackage(
	URI "gh:raysan5/raylib#6.2"
	OPTIONS "BUILD_EXAMPLES OFF" "BUILD_GAMES OFF" "GLFW_BUILD_WAYLAND ON" "CUSTOMIZE_BUILD ON" "SUPPORT_MODULE_RAUDIO OFF" "SUPPORT_MODULE_RMODELS OFF"
	# Allows the built-in GLFW backend to use the xdg-toplevel-icon-v1 to set the window icon
	# For some reason, GLFW doesn't do this by default. Don't ask why.
	PATCHES "resources/raylib_glfw_wayland_icon.patch"
)
# battery-embed
CPMAddPackage("gh:batterycenter/embed@1.2.19")
# pxtone
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/src/thirdparty/pxtone/")
# nativefiledialog
CPMAddPackage(
	URI "gh:btzy/nativefiledialog-extended@1.4.1"
	OPTIONS "NFD_BUILD_TESTS OFF" "NFD_INSTALL OFF" "NFD_PORTAL ON"
)

file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp" "${CMAKE_CURRENT_LIST_DIR}/src/*.c") # Define PROJECT_SOURCES as a list of all source files
list(FILTER PROJECT_SOURCES EXCLUDE REGEX "${CMAKE_CURRENT_LIST_DIR}/src/thirdparty/pxtone/") # Do not include pxtone sources, idiot
set(PROJECT_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/src/") # Define PROJECT_INCLUDE to be the path to the include directory of the project

add_compile_definitions(NO_FONT_AWESOME) # Please shut the fuck up

if(ENABLE_ASAN)
  if(MSVC)
    add_compile_options(/fsanitize=address /Zi)
  else()
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address)
  endif()
endif()

add_executable(${PROJECT_NAME} WIN32)
target_sources(${PROJECT_NAME} PRIVATE ${PROJECT_SOURCES})
if (WIN32) # Add app icon
	target_sources(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/resources/windows/norgview.rc")
endif()
target_include_directories(${PROJECT_NAME} PRIVATE ${PROJECT_INCLUDE})
target_link_libraries(${PROJECT_NAME} PRIVATE raylib libpxtone_static nfd)

set(TIMESTAMP_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/timestamp.h")

add_custom_target(update_timestamp ALL
    COMMAND ${CMAKE_COMMAND}
        -D "OUTPUT_FILE=${TIMESTAMP_HEADER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/timestamp.cmake"
    BYPRODUCTS "${TIMESTAMP_HEADER}"
    COMMENT "Updating build timestamp"
)

add_dependencies(${PROJECT_NAME} update_timestamp)
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/")

b_embed(${PROJECT_NAME} resources/icon.png)
b_embed(${PROJECT_NAME} resources/default.wdb)
b_embed(${PROJECT_NAME} resources/unifont.otf)
b_embed(${PROJECT_NAME} resources/background.png)
b_embed(${PROJECT_NAME} resources/progress.png)

# PiyoPiyo samples
b_embed(${PROJECT_NAME} resources/piyopiyo/BASS1.wav)
b_embed(${PROJECT_NAME} resources/piyopiyo/BASS2.wav)
b_embed(${PROJECT_NAME} resources/piyopiyo/HAT1.wav)
b_embed(${PROJECT_NAME} resources/piyopiyo/HAT2.wav)
b_embed(${PROJECT_NAME} resources/piyopiyo/SNARE1.wav)
b_embed(${PROJECT_NAME} resources/piyopiyo/SYMBAL1.wav)

# Checks if OSX and links appropriate frameworks (Only required on MacOS)
if (APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework IOKit")
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework Cocoa")
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework OpenGL")
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework AppKit")
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework UniformTypeIdentifiers")
endif()

# nativefiledialog needs these libraries to be linked manually on MinGW
if (WIN32)
	target_link_libraries(${PROJECT_NAME} PRIVATE ole32 uuid shell32 -static)
endif()

# Make sure the executable lands in the release folder
set_target_properties(${PROJECT_NAME} PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/release"
)
