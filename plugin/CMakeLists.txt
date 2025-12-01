# Define the source files
set(SOURCES
    coopserver.cpp
    ws_server.cpp
    state_encoder/tiles.cpp
    state_encoder/ui_state.cpp
    state_encoder/events.cpp
)

# Create the shared library
add_library(coopserver SHARED ${SOURCES})

# Set the output suffix to .plug.dll (Windows) or .plug.so (Linux/macOS)
set_target_properties(coopserver PROPERTIES PREFIX "")
if(WIN32)
    set_target_properties(coopserver PROPERTIES SUFFIX ".plug.dll")
else()
    set_target_properties(coopserver PROPERTIES SUFFIX ".plug.so")
endif()

target_link_libraries(coopserver PRIVATE dfhack dfhack-version jsoncpp_static)

# Link WebSocket implementation (asio or Civetweb)
# For now, we assume ASIO is header-only and available, or Civetweb is linked.
# Example for linking a library if needed:
# target_link_libraries(coopserver PRIVATE asio) 
# Or if using system threads:
if(UNIX)
    target_link_libraries(coopserver PRIVATE pthread)
endif()

if(WIN32)
    target_link_libraries(coopserver PRIVATE ws2_32)
endif()