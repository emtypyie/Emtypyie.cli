cmake_minimum_required(VERSION 3.15)

file(STRINGS src/version.h VERSION_LINE REGEX "define EMTY_VERSION")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" EMTY_VERSION "${VERSION_LINE}")
project(emtypyie-cli-c VERSION ${EMTY_VERSION} LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(emtypyie
    src/main.c
    src/commands.c
    src/shell.c
    src/theme.c
    src/util.c
    src/fetch.c
    src/update.c
    src/project.c
    src/verify.c
    src/sha256.c
    src/template.c
    src/runtime.c
    src/bakafetch.c
    src/larpino.cpp
    lib/cJSON.c
)

target_include_directories(emtypyie PRIVATE src lib)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(emtypyie PRIVATE -Wall -Wextra -Wno-format-truncation -ffunction-sections -fdata-sections)
    if(NOT APPLE)
        target_link_options(emtypyie PRIVATE -Wl,--gc-sections -s)
    endif()
endif()

if(WIN32)
    target_link_libraries(emtypyie PRIVATE winhttp bcrypt)
    if(MINGW)
        # Without this the exe needs libstdc++-6.dll and libgcc_s_seh-1.dll next to it.
        target_link_options(emtypyie PRIVATE -static)
    endif()
else()
    find_package(CURL REQUIRED)
    find_package(OpenSSL REQUIRED)
    find_package(Threads REQUIRED)
    target_link_libraries(emtypyie PRIVATE CURL::libcurl OpenSSL::Crypto Threads::Threads)
endif()
