cmake_minimum_required(VERSION 3.22.1)
project(hindengine LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Official Lua 5.4 sources, downloaded at build time and verified by hash.
include(FetchContent)
FetchContent_Declare(lua URL https://www.lua.org/ftp/lua-5.4.6.tar.gz
    URL_HASH SHA256=7d5ea1b9cb6aa0b59ca3dde1c6adcb57ef83a1ba8e5432c0ecd06bf439b3ad88)
FetchContent_GetProperties(lua)
if(NOT lua_POPULATED)
  FetchContent_Populate(lua)
endif()
file(GLOB LUA_SRC ${lua_SOURCE_DIR}/src/*.c)
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac)\\.c$")
add_library(lua STATIC ${LUA_SRC})
target_include_directories(lua PUBLIC ${lua_SOURCE_DIR}/src)
target_compile_definitions(lua PRIVATE LUA_USE_POSIX)
set_target_properties(lua PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(hindengine SHARED
    engine/Script.cpp
    jni_bridge.cpp
    engine/Engine.cpp
    engine/SceneIO.cpp
    engine/Components.cpp
    engine/Physics.cpp
    engine/Ai.cpp
    engine/Render.cpp
    engine/Model.cpp)

target_include_directories(hindengine PRIVATE engine third_party)
find_library(log-lib log)
target_link_libraries(hindengine lua GLESv3 ${log-lib})
target_link_options(hindengine PRIVATE -Wl,-z,max-page-size=16384)
