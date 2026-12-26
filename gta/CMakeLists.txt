# GtaAcLink.asi - loaded by ScriptHookV. Windows + MSVC only. No ScriptHookV SDK needed (see shv/main.h).
set(SHV_INC "${CMAKE_CURRENT_SOURCE_DIR}/shv")
set(SHV_DEF "${SHV_INC}/ScriptHookV.def")
set(SHV_LIB "${CMAKE_CURRENT_BINARY_DIR}/ScriptHookV.lib")
add_custom_command(OUTPUT "${SHV_LIB}"
                   COMMAND "${CMAKE_AR}" /nologo "/def:${SHV_DEF}" /machine:x64 "/out:${SHV_LIB}"
                   DEPENDS "${SHV_DEF}" COMMENT "ScriptHookV import library from ScriptHookV.def")
add_custom_target(shv_import_lib DEPENDS "${SHV_LIB}")
add_library(GtaAcLink SHARED src/main.cpp src/game_shv.cpp src/race_shv.cpp src/fuel_shv.cpp src/hud_shv.cpp src/shm_win.cpp src/vehicle_mem.cpp src/crash_note.cpp src/user_dir.cpp)
add_dependencies(GtaAcLink shv_import_lib)
target_include_directories(GtaAcLink PRIVATE "${SHV_INC}")
target_link_libraries(GtaAcLink PRIVATE gtalogic "${SHV_LIB}" shell32)
target_compile_definitions(GtaAcLink PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
set_target_properties(GtaAcLink PROPERTIES SUFFIX ".asi")
