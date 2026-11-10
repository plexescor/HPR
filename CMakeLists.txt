cmake_minimum_required(VERSION 3.21)

project(HPR)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_BUILD_PARALLEL_LEVEL 8)

set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(
    Slint
    GIT_REPOSITORY https://github.com/slint-ui/slint.git
    GIT_TAG 774a97a
    SOURCE_SUBDIR api/cpp
)

set(SLINT_FEATURE_RENDERER_FEMTOVG OFF CACHE INTERNAL "Disable default hardware vector graphics")
set(SLINT_FEATURE_BACKEND_QT OFF CACHE INTERNAL "Disable Qt backend")
set(SLINT_FEATURE_BACKEND_LINUXKMS OFF CACHE INTERNAL "Disable Linux KMS backend")

set(SLINT_FEATURE_RENDERER_SKIA OFF CACHE INTERNAL "Enable Skia library framework")

set(SLINT_FEATURE_RENDERER_SKIA_SOFTWARE ON CACHE INTERNAL "Enable dedicated Skia software renderer")
set(SLINT_FEATURE_RENDERER_FEMTOVG ON CACHE INTERNAL "")
set(SLINT_FEATURE_RENDERER_FEMTOVG_WGPU ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(Slint)

# Find libdbus-1 on Linu
if(LINUX)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(DBUS REQUIRED dbus-1)
endif()



file(GLOB_RECURSE APPSTATE src/appState/*.cpp)
file(GLOB_RECURSE DATABASE src/database/*.cpp)
file(GLOB_RECURSE EXTENSION src/extension/*.cpp)
file(GLOB_RECURSE LIMITS src/limits/*.cpp)
file(GLOB_RECURSE MISC src/miscellaneous/*.cpp)
file(GLOB_RECURSE PATTERN src/pattern/*.cpp)
file(GLOB_RECURSE UI src/ui-cpp/*.cpp)
file(GLOB_RECURSE WINDOW src/window/*.cpp)
file(GLOB_RECURSE TIMELINE src/timeline/*.cpp)
file(GLOB_RECURSE MINIZ external/miniz/*.c)

set(SOURCES
    src/main.cpp
    ${APPSTATE}
    ${DATABASE}
    ${EXTENSION}
    ${LIMITS}
    ${MISC}
    ${PATTERN}
    ${UI}
    ${WINDOW}
    ${TIMELINE}
    ${MINIZ}
    external/sqLite/sqlite3.c
)

if(WIN32)
    add_compile_definitions(NOMINMAX)
    list(APPEND SOURCES external/wintoast/wintoastlib.cpp assets/app.rc)
endif()

if(WIN32)
    add_executable(HPR WIN32 ${SOURCES})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}")
elseif(LINUX)
    add_executable(HPR ${SOURCES})
endif()

# Lua static lib
file(GLOB_RECURSE LUA_SOURCES "external/lua/*.c")
list(FILTER LUA_SOURCES EXCLUDE REGEX ".*(lua|luac)\\.c$")
add_library(lua_static STATIC ${LUA_SOURCES})

if (MSVC)
    target_compile_options(HPR PRIVATE /MP $<$<CONFIG:Release,MinSizeRel>:/O1 /GL /Gy /Gw>)
    target_link_options(HPR PRIVATE $<$<CONFIG:Release,MinSizeRel>:/LTCG /OPT:REF /OPT:ICF>)
    target_compile_options(lua_static PRIVATE /MP $<$<CONFIG:Release,MinSizeRel>:/O1 /GL /Gy /Gw>)
endif()

target_include_directories(lua_static PUBLIC external/lua/)
if(LINUX)
    target_compile_definitions(lua_static PRIVATE LUA_USE_LINUX)
endif()

# Link to HPR
target_link_libraries(HPR PRIVATE lua_static)

# sol2 headers
target_include_directories(HPR PRIVATE external/sol2/)

target_link_libraries(HPR PRIVATE Slint::Slint)

if(WIN32)
    target_link_libraries(HPR PRIVATE winhttp ws2_32 Imm32 UxTheme)
    target_include_directories(HPR PRIVATE external/wintoast/)

    # Automatically copy all linked runtime DLLs (including Slint) next to HPR.exe
    add_custom_command(TARGET HPR POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:HPR>
            $<TARGET_FILE_DIR:HPR>
        COMMAND_EXPAND_LISTS
    )
elseif(LINUX)
    find_package(CURL REQUIRED)
    target_link_libraries(HPR PRIVATE ${DBUS_LIBRARIES} CURL::libcurl)
    target_include_directories(HPR PRIVATE ${DBUS_INCLUDE_DIRS})

    target_link_options(HPR PRIVATE "-static-libgcc" "-static-libstdc++")
endif()

slint_target_sources(HPR src/ui/app-window.slint)

# Embed resources directly into the application binary instead of relying on absolute paths
set_target_properties(HPR PROPERTIES 
    SLINT_EMBED_RESOURCES embed-files
)

target_include_directories(HPR
    PRIVATE
    include/
    external/sqLite/
    external/sqlite_modern_cpp
    external/sqlite_modern_cpp/sqlite_modern_cpp
    external/sqlite_modern_cpp/sqlite_modern_cpp/lists
    external/sqlite_modern_cpp/sqlite_modern_cpp/utility
    external/miniz/
)

# Copy some aliases.csv to binary path
add_custom_command(TARGET HPR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/shippedWithBinary/aliases.csv
    $<TARGET_FILE_DIR:HPR>/aliases.csv
)

# Copy some ui to shipped with binary path
file(COPY ${CMAKE_SOURCE_DIR}/src/ui
     DESTINATION ${CMAKE_SOURCE_DIR}/shippedWithBinary)

# Copy some tabAliases.csv to binary path
add_custom_command(TARGET HPR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/shippedWithBinary/tabAliases.csv
    $<TARGET_FILE_DIR:HPR>/tabAliases.csv
)

# Copy some projectAliases.csv to binary path
add_custom_command(TARGET HPR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/shippedWithBinary/projectAliases.csv
    $<TARGET_FILE_DIR:HPR>/projectAliases.csv
)


# Copy config.csv to binary path
add_custom_command(TARGET HPR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/shippedWithBinary/config.csv
    $<TARGET_FILE_DIR:HPR>/config.csv
)

# Copy some config installer to binary path
if(UNIX)
    add_custom_command(TARGET HPR POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/shippedWithBinary/installHPRConfigAndUi.sh
        $<TARGET_FILE_DIR:HPR>/installHPRConfigAndUi.sh
    )

else()

    # Copy some config installer to binary path, windows
    add_custom_command(TARGET HPR POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/shippedWithBinary/installHPRConfigAndUi.bat
        $<TARGET_FILE_DIR:HPR>/installHPRConfigAndUi.bat
    )
endif()

#copy assets folder next to binary on every build
add_custom_command(TARGET HPR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/assets
    $<TARGET_FILE_DIR:HPR>/assets
)

#copy ui folder to binary every build
add_custom_command(TARGET HPR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/src/ui
    $<TARGET_FILE_DIR:HPR>/ui
)


if(UNIX)
    add_custom_command(TARGET HPR POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/shippedWithBinary/installWindowCallsExtension.sh
        $<TARGET_FILE_DIR:HPR>/installWindowCallsExtension.sh
    )

    add_custom_command(TARGET HPR POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${slint_BINARY_DIR}/libslint_cpp.so"
            $<TARGET_FILE_DIR:HPR>
    )

    set_target_properties(HPR PROPERTIES
        BUILD_RPATH "$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
    )
endif()

# Standalone updater executable
add_executable(HPRUpdater src/updater/main.cpp)
set_target_properties(HPRUpdater PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
)
if(WIN32)
    set_target_properties(HPRUpdater PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(HPRUpdater PRIVATE shell32)
endif()
if(UNIX)
    target_link_options(HPRUpdater PRIVATE "-static-libgcc" "-static-libstdc++")
endif()
add_dependencies(HPR HPRUpdater)

# Optional regression tests for pure logic (no Slint/AppState dependencies).
option(HPR_BUILD_TESTS "Build HPR regression tests" OFF)
if(HPR_BUILD_TESTS)
    enable_testing()
    add_executable(switch_history_stats_test tests/pattern/switch_history_stats_test.cpp)
    target_include_directories(switch_history_stats_test PRIVATE include/)
    add_test(NAME switch_history_stats_test COMMAND switch_history_stats_test)
endif()
