function(turnings_test name)
  cmake_parse_arguments(T "" "" "LIBS;LABELS" ${ARGN})
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE ${T_LIBS} Qt6::Test)
  target_compile_definitions(${name} PRIVATE DEFS_DIR="${PROJECT_SOURCE_DIR}/synthdefs/compiled")
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "${T_LABELS}")
endfunction()

turnings_test(test_mechanism LIBS turnings_core LABELS unit)

# Plays a piece offline through scsynth and measures it: render PIECE TURNS OUT.wav
add_executable(render render.cpp)
target_link_libraries(render PRIVATE turnings_core)
target_compile_definitions(render PRIVATE DEFS_DIR="${PROJECT_SOURCE_DIR}/synthdefs/compiled")

# Writes the pieces that come with Totems II: make_examples DIR
add_executable(make_examples make_examples.cpp)
target_link_libraries(make_examples PRIVATE turnings_core)

if(TARGET turnings_ui)
  turnings_test(test_sound LIBS turnings_ui LABELS integration)
  set_tests_properties(test_sound PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
  turnings_test(test_ui LIBS turnings_ui LABELS unit)
  set_tests_properties(test_ui PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)     # never on the screen
  # Draws the window to a picture: shot OUT.png PIECE [state]
  add_executable(shot shot.cpp)
  target_link_libraries(shot PRIVATE turnings_ui Qt6::Test)
  target_compile_definitions(shot PRIVATE DEFS_DIR="${PROJECT_SOURCE_DIR}/synthdefs/compiled")
endif()
if(TARGET turnings_ui)
  # Measures what lies behind the sculptures by itself: backdrop PIECE [DIR]. By a clock that only macOS has
  if(APPLE)
    add_executable(backdrop backdrop.cpp)
    target_link_libraries(backdrop PRIVATE turnings_ui Qt6::Test)
    target_compile_definitions(backdrop PRIVATE DEFS_DIR="${PROJECT_SOURCE_DIR}/synthdefs/compiled")
  endif()

  # Measures how often the window draws while a piece runs: frames PIECE [seconds]
  add_executable(frames frames.cpp)
  target_link_libraries(frames PRIVATE turnings_ui Qt6::Test)
  target_compile_definitions(frames PRIVATE DEFS_DIR="${PROJECT_SOURCE_DIR}/synthdefs/compiled")
endif()
