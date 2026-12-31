cmake_minimum_required(VERSION 3.24)
project(TotemsII VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Test)
# Qt 6.8 links AGL, which the macOS 26 SDK no longer ships. Nothing here uses it.
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
  get_target_property(_gl WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_gl)
    list(FILTER _gl EXCLUDE REGEX "AGL")
    set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_gl}")
  endif()
endif()
if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()
add_compile_definitions(QT_NO_CAST_TO_ASCII QT_NO_KEYWORDS)

# The sound: the scsynth connection and instrument files, taken from Totems.
add_library(turnings_sc STATIC
  src/sc/osc.cpp src/sc/clock.cpp src/sc/registry.cpp src/sc/voice.cpp src/sc/backend.cpp src/sc/wav.cpp src/sc/server.cpp)
target_include_directories(turnings_sc PUBLIC src)
target_link_libraries(turnings_sc PUBLIC Qt6::Core Qt6::Network)

# The sculpture as data, how it runs, and how its shape is read as sound.
add_library(turnings_core STATIC
  src/core/model.cpp src/core/totem.cpp src/core/blocks.cpp src/core/mechanism.cpp src/core/rewrite.cpp src/core/sound.cpp src/core/examples.cpp src/core/ported.cpp src/run/player.cpp)
target_link_libraries(turnings_core PUBLIC turnings_sc)

option(TURNINGS_GUI "Build the desktop application" ON)
if(TURNINGS_GUI)
add_library(turnings_ui STATIC src/ui/solid.cpp src/ui/scene.cpp src/ui/canvas.cpp src/ui/view.cpp src/ui/blocks.cpp src/ui/actions.cpp src/ui/keys.cpp src/ui/navigator.cpp src/ui/transport.cpp src/ui/chooser.cpp src/ui/bench.cpp src/ui/keep.cpp src/ui/window.cpp)
target_link_libraries(turnings_ui PUBLIC turnings_core Qt6::Widgets)

add_executable(TotemsII MACOSX_BUNDLE WIN32 src/ui/main.cpp)
target_link_libraries(TotemsII PRIVATE turnings_ui)
target_compile_definitions(TotemsII PRIVATE TURNINGS_VERSION="${PROJECT_VERSION}")
set_target_properties(TotemsII PROPERTIES
  OUTPUT_NAME "Totems II"
  MACOSX_BUNDLE_GUI_IDENTIFIER org.totems.TotemsII
  MACOSX_BUNDLE_BUNDLE_NAME "Totems II"
  MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
  MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})
if(APPLE)
  set(TURNINGS_RESOURCE_DIR $<TARGET_FILE_DIR:TotemsII>/../Resources)
else()
  set(TURNINGS_RESOURCE_DIR $<TARGET_FILE_DIR:TotemsII>)
endif()
add_custom_target(stage_resources ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/synthdefs/compiled ${TURNINGS_RESOURCE_DIR}/synthdefs
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/examples ${TURNINGS_RESOURCE_DIR}/examples VERBATIM)
add_dependencies(stage_resources TotemsII)
endif()

# Rebuilding the instruments needs sclang. The compiled files are included, so building the app does not.
include(cmake/find_supercollider.cmake)
add_custom_target(build_synthdefs
  COMMAND ${CMAKE_COMMAND} -DSCLANG=${SCLANG} -DSCRIPT=${PROJECT_SOURCE_DIR}/synthdefs/build.scd
          -DMANIFESTS=${PROJECT_SOURCE_DIR}/synthdefs/manifests -DOUT=${PROJECT_SOURCE_DIR}/synthdefs/compiled
          -DWORK=${CMAKE_BINARY_DIR}/synthdefs-work -P ${PROJECT_SOURCE_DIR}/cmake/build_synthdefs.cmake
  USES_TERMINAL VERBATIM)

enable_testing()
add_subdirectory(tests)
