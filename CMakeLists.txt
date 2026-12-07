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
