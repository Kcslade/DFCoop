cmake_minimum_required(VERSION 3.10)
project(dfcoop)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add DFHack library include path
# We assume the DFHack structure from the clone
include_directories(ext/dfhack/library/include)
include_directories(ext/dfhack/library/proto)
include_directories(ext/dfhack/depends/protobuf)
include_directories(ext/dfhack/depends/lua/include)
include_directories(ext/dfhack/depends/jsoncpp-sub/include)

# Build DFHack (required for generated headers and libraries)
# We disable plugins and other extras to speed up build
set(BUILD_PLUGINS OFF CACHE BOOL "" FORCE)
set(BUILD_STONESENSE OFF CACHE BOOL "" FORCE)
add_subdirectory(ext/dfhack)

# Add plugin/ as a DFHack plugin target
add_subdirectory(plugin)
