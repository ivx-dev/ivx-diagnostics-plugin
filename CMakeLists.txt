# For an image: a build with the target's own SDK (ivx-hmi plugins/plugin.cmake), alone, with the sources of ivx-hmi in IVX_HMI,
# as the recipe in yocto/ does it:   cmake -S . -B build -DIVX_HMI=<ivx-hmi>
# Needs gRPC and Protobuf (vehicle/link) and nlohmann-json's header.
cmake_minimum_required(VERSION 3.25)
project(ivx_plugin_diagnostics LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_SKIP_RPATH ON)
find_package(TheiaNode CONFIG REQUIRED)
find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
include(GNUInstallDirs)
add_subdirectory(${IVX_HMI}/plugins/common ${CMAKE_BINARY_DIR}/plugins_common)
add_subdirectory(${IVX_HMI}/vehicle/link ${CMAKE_BINARY_DIR}/vehicle_link)
include(${IVX_HMI}/plugins/plugin.cmake)
find_path(NLOHMANN_JSON_INCLUDE nlohmann/json.hpp REQUIRED)

# The messages of those whom it asks: the diagnostic service's, and State Management's.
function(messages name root message)
    theia_nanopb(${root} ${message} ${CMAKE_CURRENT_BINARY_DIR})
    add_library(${name} STATIC ${message}.pb.c)
    target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(${name} PUBLIC theia::view_node)
    set_target_properties(${name} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endfunction()
messages(diagnostic_source_pb ${CMAKE_CURRENT_SOURCE_DIR}/proto system/diagnostic_source/diagnostic_source)
messages(services_sm_pb ${IVX_HMI}/vehicle/proto system/services/sm/sm)
# The manual's imports the plugins' common messages.
get_target_property(common ivx_plugin_pb IVX_PROTO_ROOT)
theia_nanopb(${CMAKE_CURRENT_SOURCE_DIR}/proto system/car_manual/car_manual ${CMAKE_CURRENT_BINARY_DIR} ${common})
add_library(car_manual_pb STATIC system/car_manual/car_manual.pb.c)
target_include_directories(car_manual_pb PUBLIC ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(car_manual_pb PUBLIC ivx_plugin_pb theia::view_node)

# What this image says to it, NAME=VALUE each, a list: where its Databroker is and with which token (ivx-hmi vehicle/README.md),
# whether that is a vehicle's, and which car's table of codes there is.
set(IVX_DIAGNOSTICS_ENV "" CACHE STRING "IVX_VEHICLE_BROKER=host:port and what belongs to it; IVX_DIAGNOSTICS_CODES=file")
if(NOT IVX_DIAGNOSTICS_ENV)
    message(WARNING "IVX_DIAGNOSTICS_ENV is empty: the car's own signals are not read, and no code but the standard ones can be explained")
endif()
ivx_plugin(diagnostics PACKAGE diagnostics NODE Diagnostics QML Diagnostics.View IMPORTS ivx_plugin
           SOURCES core/Codes.cpp core/History.cpp core/Picture.cpp core/Signals.cpp INCLUDES core ${NLOHMANN_JSON_INCLUDE}
           ENV ${IVX_DIAGNOSTICS_ENV})
# The standard codes, beside the process, which finds them there.
install(FILES codes/standard.json DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/ivx/diagnostics)
target_link_libraries(diagnostics PRIVATE vehicle_link diagnostic_source_pb services_sm_pb car_manual_pb)

# For the emulator's image, never for a car's.
option(IVX_DIAGNOSTICS_STANDIN "Build and install the diagnostic service's stand-in and its made-up table" OFF)
if(IVX_DIAGNOSTICS_STANDIN)
    add_executable(diagnostic-source-standin standin/lib/main.cc standin/standin.cc)
    target_include_directories(diagnostic-source-standin PRIVATE standin)
    target_link_libraries(diagnostic-source-standin PRIVATE diagnostic_source_pb theia::runtime theia::tombstone)
    install(TARGETS diagnostic-source-standin RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/ivx)
    install(FILES codes/standin.json DESTINATION ${CMAKE_INSTALL_DATADIR}/ivx/diagnostics)
endif()
