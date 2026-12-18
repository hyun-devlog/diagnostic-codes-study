# scanner: OBD-II/UDS 진단기 (Tester, Raspberry Pi / Mac)
cmake_minimum_required(VERSION 3.24)
project(scanner VERSION 0.1.0 LANGUAGES CXX)

# ── C++ 표준 ─────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# clangd(VS Code)가 include 경로를 알 수 있게 compile_commands.json 생성
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── dtc: 순수 계산 library (HW 의존 없음) ────────────
add_library(dtc src/dtc.cpp)
target_include_directories(dtc PUBLIC include)
target_compile_options(dtc PRIVATE -Wall -Wextra -Wpedantic)

# ── scanner: 실행 파일 ───────────────────────────────
add_executable(scanner src/main.cpp)
target_link_libraries(scanner PRIVATE dtc)
target_compile_options(scanner PRIVATE -Wall -Wextra -Wpedantic)

# ── tests: step 07에서 GoogleTest 추가 ──────────────