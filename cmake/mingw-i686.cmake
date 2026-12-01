# Cross-Kompilierung fuer 32-Bit-Windows mit MinGW-w64 (i686).
#   Linux:   Compiler i686-w64-mingw32-gcc-posix / -g++-posix (Variante mit posix-Threads), Test mit Wine.
#   Windows: MSYS2 (Umgebung MINGW32): gcc/g++ im mingw32-Pfad; alternativ i686-w64-mingw32-gcc/g++ ohne Zusatz.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)

if(CMAKE_HOST_WIN32)
  # MSYS2: Im Pfad der MINGW32-Umgebung heissen die Compiler gcc und g++ (i686-Ziel). Wer aus einer anderen Shell baut,
  # findet die Namen mit Praefix. Gesucht wird zuerst der Name mit Praefix, dann der einfache Name.
  find_program(_AM_CC  NAMES i686-w64-mingw32-gcc gcc)
  find_program(_AM_CXX NAMES i686-w64-mingw32-g++ g++)
  find_program(_AM_RC  NAMES i686-w64-mingw32-windres windres)
  set(CMAKE_C_COMPILER   ${_AM_CC})
  set(CMAKE_CXX_COMPILER ${_AM_CXX})
  if(_AM_RC)
    set(CMAKE_RC_COMPILER ${_AM_RC})
  endif()
else()
  set(CMAKE_C_COMPILER   i686-w64-mingw32-gcc-posix)
  set(CMAKE_CXX_COMPILER i686-w64-mingw32-g++-posix)
  set(CMAKE_RC_COMPILER  i686-w64-mingw32-windres)
  set(CMAKE_FIND_ROOT_PATH /usr/i686-w64-mingw32)
  set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
  set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
  set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
  # Wine nur auf Linux (fuer Testlaeufe; das Mod selbst wird nicht ausgefuehrt)
  set(CMAKE_CROSSCOMPILING_EMULATOR wine)
endif()
