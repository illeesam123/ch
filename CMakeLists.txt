cmake_minimum_required(VERSION 3.16)
project(ch LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---- 시뮬레이션 코어(렌더링·창 시스템에 의존하지 않는 헤드리스 라이브러리) ----
add_library(chsim
  src/sim/world.cpp
  src/sim/pathfind.cpp
  src/sim/sim.cpp)
target_include_directories(chsim PUBLIC src)

# ---- 3D 렌더러 + 뷰어(SDL2 필요) ----
option(CH_BUILD_VIEWER "SDL2 가 있으면 3D 뷰어를 빌드" ON)
if(CH_BUILD_VIEWER)
  find_package(SDL2 CONFIG QUIET)
  if(TARGET SDL2::SDL2)
    set(CH_SDL2_TARGET SDL2::SDL2)
  else()
    find_path(CH_SDL2_INC SDL.h PATH_SUFFIXES SDL2 HINTS ${SDL2_INCLUDE_DIR})
    find_library(CH_SDL2_LIB NAMES SDL2 SDL2-2.0 libSDL2-2.0.so.0 HINTS ${SDL2_LIBRARY})
  endif()
  if(CH_SDL2_TARGET OR (CH_SDL2_INC AND CH_SDL2_LIB))
    add_library(chengine src/engine/gl.cpp src/engine/renderer.cpp)
    target_link_libraries(chengine PUBLIC chsim)
    add_executable(chviewer src/app/viewer.cpp)
    target_link_libraries(chviewer chengine)
    if(CH_SDL2_TARGET)
      target_link_libraries(chviewer ${CH_SDL2_TARGET})
    else()
      target_include_directories(chviewer PRIVATE ${CH_SDL2_INC})
      target_link_libraries(chviewer ${CH_SDL2_LIB} ${CMAKE_DL_LIBS})
    endif()
    if(NOT WIN32)
      add_test(NAME viewer_selftest COMMAND ${CMAKE_COMMAND} -E env SDL_VIDEODRIVER=x11 xvfb-run -a $<TARGET_FILE:chviewer> --selftest)
      set_tests_properties(viewer_selftest PROPERTIES DISABLED TRUE)  # 로컬에서 xvfb 가 있을 때 -E viewer 로 켜서 실행
    endif()
  else()
    message(STATUS "SDL2 를 찾지 못해 뷰어는 건너뜁니다(-DSDL2_INCLUDE_DIR/-DSDL2_LIBRARY 또는 SDL2 설치)")
  endif()
endif()

# ---- 헤드리스 전투 시뮬레이터 CLI ----
add_executable(chsim_cli tools/chsim_cli.cpp)
target_link_libraries(chsim_cli chsim)

# ---- 테스트 ----
enable_testing()
foreach(t rng terrain path combat)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} chsim)
  target_compile_definitions(test_${t} PRIVATE CH_GOLDEN_DIR="${CMAKE_SOURCE_DIR}/tests/golden")
  add_test(NAME ${t} COMMAND test_${t})
endforeach()
