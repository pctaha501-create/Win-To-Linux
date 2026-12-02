add_library(wtl-core STATIC distro_detector.cpp distro_detector.h package_command_planner.cpp package_command_planner.h session_backend.cpp session_backend.h universal_app_engine.cpp universal_app_engine.h)
target_link_libraries(wtl-core PUBLIC Qt6::Core)
target_include_directories(wtl-core PUBLIC .)
target_compile_options(wtl-core PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic>)
