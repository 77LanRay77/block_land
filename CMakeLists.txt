cmake_minimum_required(VERSION 3.24)
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "可執行的最低 macOS 版本")
project(Fangyu VERSION 1.1.0 LANGUAGES CXX OBJCXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_CXX_FLAGS_RELEASE "-O3")
set(CMAKE_OBJCXX_FLAGS_RELEASE "-O2")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 除了進入點以外的所有程式都放進函式庫，讓測試程式也能連結
file(GLOB_RECURSE FANGYU_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.mm)
list(REMOVE_ITEM FANGYU_SOURCES ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(fangyu_core STATIC ${FANGYU_SOURCES})
target_include_directories(fangyu_core PUBLIC src)
target_compile_definitions(fangyu_core PUBLIC GL_SILENCE_DEPRECATION FANGYU_VERSION="${PROJECT_VERSION}")
target_compile_options(fangyu_core PRIVATE -Wall -Wextra)
set_source_files_properties(src/platform/MacWindow.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-Wno-unused-parameter;-Wno-deprecated-declarations")
target_link_libraries(fangyu_core PUBLIC
  "-framework Cocoa" "-framework OpenGL" "-framework CoreGraphics" "-framework CoreText" "-framework ImageIO" "-framework AudioToolbox" "-framework QuartzCore")

add_executable(fangyu src/main.cpp)
target_link_libraries(fangyu PRIVATE fangyu_core)

file(GLOB FANGYU_TESTS CONFIGURE_DEPENDS tests/*.cpp)
if(FANGYU_TESTS)
  add_executable(fangyu_tests ${FANGYU_TESTS})
  target_link_libraries(fangyu_tests PRIVATE fangyu_core)
endif()

# 開發工具
add_executable(fangyu_snapshot tools/snapshot.cpp)
target_link_libraries(fangyu_snapshot PRIVATE fangyu_core)
add_executable(fangyu_playtest tools/playtest.cpp)
target_link_libraries(fangyu_playtest PRIVATE fangyu_core)
add_executable(fangyu_icon tools/icon.cpp)
target_link_libraries(fangyu_icon PRIVATE fangyu_core)
