cmake_minimum_required(VERSION 3.16)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
project(CrazyJumper C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# OFF: use the SDL2 installed on the system (development).
# ON: download and build SDL2 statically (release builds, no DLL to ship).
option(CJ_VENDOR_SDL "Build SDL2 and SDL2_image from source" OFF)
option(CJ_BUILD_GAME "Build the game executable (needs SDL2)" ON)
option(CJ_BUILD_TESTS "Build the unit tests" ON)

if(MSVC)
  # static C runtime: the .exe runs without installing the VC++ redistributable
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(SDL_FORCE_STATIC_VCRT ON CACHE BOOL "" FORCE)
  add_compile_options(/W3 /D_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra)
endif()

# ---- game logic: plain C99, no SDL ----
file(GLOB CJ_GAME_SOURCES CONFIGURE_DEPENDS src/game/*.c)
add_library(cjgame STATIC ${CJ_GAME_SOURCES})
target_include_directories(cjgame PUBLIC src)
if(NOT MSVC)
  target_link_libraries(cjgame PUBLIC m)
endif()

# ---- SDL2 platform ----
if(CJ_BUILD_GAME)
  if(CJ_VENDOR_SDL)
    include(FetchContent)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    set(SDL2IMAGE_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
    set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL2IMAGE_INSTALL OFF CACHE BOOL "" FORCE)
    foreach(fmt AVIF BMP GIF JPG JXL LBM PCX PNM QOI SVG TGA TIF WEBP XCF XPM XV)
      set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDL2IMAGE_PNG ON CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
      URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz)
    FetchContent_Declare(SDL2_image
      URL https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.12/SDL2_image-2.8.12.tar.gz)
    FetchContent_MakeAvailable(SDL2 SDL2_image)
    set(CJ_SDL_LIBS SDL2_image::SDL2_image-static SDL2::SDL2-static)
    if(TARGET SDL2::SDL2main)
      list(PREPEND CJ_SDL_LIBS SDL2::SDL2main)
    endif()
  else()
    find_package(SDL2 REQUIRED CONFIG)
    find_package(SDL2_image REQUIRED CONFIG)
    set(CJ_SDL_LIBS SDL2_image::SDL2_image SDL2::SDL2)
    if(TARGET SDL2::SDL2main)
      list(PREPEND CJ_SDL_LIBS SDL2::SDL2main)
    endif()
  endif()

  file(GLOB CJ_ASSET_FILES CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR} assets/*/*)
  add_executable(CrazyJumper WIN32 MACOSX_BUNDLE src/platform/sdl2/main.c)
  target_link_libraries(CrazyJumper PRIVATE cjgame ${CJ_SDL_LIBS})
  target_compile_definitions(CrazyJumper PRIVATE CJ_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
  if(APPLE)
    set_target_properties(CrazyJumper PROPERTIES
      MACOSX_BUNDLE_BUNDLE_NAME "Crazy Jumper"
      MACOSX_BUNDLE_GUI_IDENTIFIER "com.anki.crazyjumper"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1")
    foreach(f ${CJ_ASSET_FILES})
      get_filename_component(d ${f} DIRECTORY)
      target_sources(CrazyJumper PRIVATE ${f})
      set_source_files_properties(${f} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/${d})
    endforeach()
  else()
    # assets/ next to the executable
    add_custom_command(TARGET CrazyJumper POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:CrazyJumper>/assets)
  endif()
endif()

# ---- tests (headless platform) ----
if(CJ_BUILD_TESTS)
  enable_testing()
  foreach(t input game physics)
    add_executable(test_${t} tests/test_${t}.c src/platform/null/plat_null.c)
    target_link_libraries(test_${t} PRIVATE cjgame)
    target_compile_definitions(test_${t} PRIVATE CJ_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets"
                                                CJ_SOURCE_TESTS="${CMAKE_SOURCE_DIR}/tests")
    add_test(NAME ${t} COMMAND test_${t})
  endforeach()
endif()
