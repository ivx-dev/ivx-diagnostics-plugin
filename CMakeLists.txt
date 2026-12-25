# For an image: a build with the target's own SDK (plugins/plugin.cmake).
include(${CMAKE_SOURCE_DIR}/plugins/plugin.cmake)
ivx_plugin(diagnostics PACKAGE diagnostics NODE Diagnostics QML Diagnostics.View IMPORTS ivx_plugin)
