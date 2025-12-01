# Install script for directory: D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files/dfcoop")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/json" TYPE FILE FILES
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/allocator.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/assertions.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/config.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/forwards.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/json.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/json_features.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/reader.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/value.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/version.h"
    "D:/Redemption/dfcoop/ext/dfhack/depends/jsoncpp-sub/include/json/writer.h"
    )
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "D:/Redemption/dfcoop/build/ext/dfhack/depends/jsoncpp-sub/include/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
