# AdventureMod fuer kyubu -- Bau mit MinGW-w64 (i686) oder MSVC (Win32).
#   Linux:   cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake && cmake --build build -j
#   Windows: cmake -B build -A Win32 && cmake --build build --config Release
# Ergebnis: build/adventuremod/ (mod.toml, config.toml, bin/adventuremod.dll) -> in den Ordner mods\ des Spiels kopieren.
cmake_minimum_required(VERSION 3.20)
project(adventuremod CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Cube World ist 32 Bit: mit -A Win32 (MSVC) oder einem i686-MinGW bauen")
endif()

set(MOD_ID adventuremod)
set(STAGE ${CMAKE_BINARY_DIR}/${MOD_ID})

file(GLOB_RECURSE SDK_SRC CONFIGURE_DEPENDS AdventureSDK/*.cpp)
file(GLOB_RECURSE MOD_SRC CONFIGURE_DEPENDS AdventureMod/*.cpp)

add_library(${MOD_ID} SHARED ${SDK_SRC} ${MOD_SRC})
set_target_properties(${MOD_ID} PROPERTIES PREFIX "" RUNTIME_OUTPUT_DIRECTORY ${STAGE}/bin
                      RUNTIME_OUTPUT_DIRECTORY_RELEASE ${STAGE}/bin LIBRARY_OUTPUT_DIRECTORY ${STAGE}/bin)
target_compile_features(${MOD_ID} PRIVATE cxx_std_20)

# Include-Pfade: SDK, Spieltypen, kyubu, und jeder Themenordner des Mods (Bausteine binden sich gegenseitig ueber den Dateinamen ein)
file(GLOB MOD_DIRS LIST_DIRECTORIES true CONFIGURE_DEPENDS AdventureMod/*)
set(MOD_INC "")
foreach(d ${MOD_DIRS})
  if(IS_DIRECTORY ${d})
    list(APPEND MOD_INC ${d})
  endif()
endforeach()
target_include_directories(${MOD_ID} PRIVATE AdventureSDK AdventureSDK/Spiel sdk/kyubu ${MOD_INC})
target_compile_definitions(${MOD_ID} PRIVATE WIN32 _WINDOWS _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)

if(MSVC)
  set_property(TARGET ${MOD_ID} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
  target_compile_options(${MOD_ID} PRIVATE /utf-8 /W3)
else()
  target_compile_options(${MOD_ID} PRIVATE -O2 -msse2 -mfpmath=sse -fms-extensions -Wno-multichar -Wno-unknown-pragmas
                         -Wno-attributes -Wno-unused-variable -Wno-unused-function -Wno-sign-compare)
  target_link_options(${MOD_ID} PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--enable-stdcall-fixup)
endif()
target_link_libraries(${MOD_ID} PRIVATE d3d9 gdiplus ws2_32 user32 gdi32 comctl32 comdlg32 shell32 shlwapi ole32 winmm psapi dbghelp)

add_custom_command(TARGET ${MOD_ID} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/mod.toml ${STAGE}/mod.toml
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/config.toml ${STAGE}/config.toml)
