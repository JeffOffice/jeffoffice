# The launchers: one small program for each app, which tests the processor and then starts the real program (packaging/launcher/). Qt (and our translation engine) stop
# at start on a processor without SSE4.1, SSE4.2, and POPCNT, before any of our code runs and with no window, so the test has to be made by a program that does not load
# them. A launcher is compiled for the baseline 64-bit processor (the flags below) and uses only the system's own libraries.
#
#   Linux: <build>/jeffpub (and jeffdeck, jeffwrite, jeffcrunch), beside the real JeffPub: the command the desktop entries run; it execs the real program.
#   Windows: <build>/JeffPub-start.exe (and its kin); the installer's folder has it as JeffPub.exe, with the real program as JeffPub-app.exe (the packaging step renames).
#   macOS: none (every Intel Mac that runs a macOS we support has SSE4.2, and the Apple-silicon ones are another kind of processor).
#
# The launcher built here has no way to be forced into the unsupported path. The test variants (launchertests only) do: JO_TEST_FORCE_UNSUPPORTED=1.

set(JO_LAUNCHER_DIR ${CMAKE_SOURCE_DIR}/packaging/launcher)
set(JO_LAUNCHERS "")
if(APPLE)
  set(JO_HAVE_LAUNCHERS OFF)
else()
  set(JO_HAVE_LAUNCHERS ON)
endif()

# Flags of the baseline: no SSE4, no POPCNT, no AVX, whatever the compiler's own default is (some distributions' compilers default to a newer level).
function(jo_launcher_flags target)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    target_compile_options(${target} PRIVATE -march=x86-64 -mtune=generic -mno-sse4.1 -mno-sse4.2 -mno-popcnt -mno-avx)
  endif()
  target_compile_options(${target} PRIVATE -O2 -fno-exceptions -fno-rtti)
  target_include_directories(${target} PRIVATE ${JO_LAUNCHER_DIR})
  set_target_properties(${target} PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
  # Nothing but the C library and the system's: not libstdc++ (as-needed drops it when nothing uses it).
  if(WIN32)
    target_link_options(${target} PRIVATE -static -mwindows)
  else()
    target_link_options(${target} PRIVATE -Wl,--as-needed)
  endif()
endfunction()

# jo_add_launcher(<app target> <real program's name, as the app's OUTPUT_NAME> <lower-case command>): the release launcher of one app.
function(jo_add_launcher app real lower)
  if(NOT JO_HAVE_LAUNCHERS)
    return()
  endif()
  set(name ${app}_launcher)
  if(WIN32)
    add_executable(${name} WIN32 ${JO_LAUNCHER_DIR}/launcher_win.cpp)
    target_compile_definitions(${name} PRIVATE "JO_LAUNCH_REAL=L\"${real}-app.exe\"")
    set_target_properties(${name} PROPERTIES OUTPUT_NAME "${real}-start" RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
  else()
    add_executable(${name} ${JO_LAUNCHER_DIR}/launcher_linux.cpp)
    target_compile_definitions(${name} PRIVATE "JO_LAUNCH_REAL=\"${real}\"")
    set_target_properties(${name} PROPERTIES OUTPUT_NAME ${lower} RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
  endif()
  jo_launcher_flags(${name})
  add_dependencies(${app} ${name})
  set(JO_LAUNCHERS ${JO_LAUNCHERS} ${name} PARENT_SCOPE)
endfunction()

# The test side (tests/shell/tst_launcher.cpp): the launcher with the test hook, a stand-in real program for it to start, and a probe compiled with the SSE4.2 flags.
function(jo_add_launcher_tests)
  qt_add_executable(launchertests tests/shell/tst_launcher.cpp)
  target_link_libraries(launchertests PRIVATE Qt6::Test)
  target_include_directories(launchertests PRIVATE ${JO_LAUNCHER_DIR})
  set_target_properties(launchertests PROPERTIES WIN32_EXECUTABLE OFF)
  add_test(NAME launchertests COMMAND launchertests)
  set_tests_properties(launchertests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  if(NOT JO_HAVE_LAUNCHERS)
    return()
  endif()
  add_executable(jolaunch_fake_real EXCLUDE_FROM_ALL ${JO_LAUNCHER_DIR}/fake_real.cpp)
  set_target_properties(jolaunch_fake_real PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/launchertest)
  if(WIN32)
    add_executable(jolaunch_hooked EXCLUDE_FROM_ALL WIN32 ${JO_LAUNCHER_DIR}/launcher_win.cpp)
    target_compile_definitions(jolaunch_hooked PRIVATE "JO_LAUNCH_REAL=L\"jolaunch_fake_real.exe\"" JO_LAUNCHER_TESTHOOK=1)
  else()
    add_executable(jolaunch_hooked EXCLUDE_FROM_ALL ${JO_LAUNCHER_DIR}/launcher_linux.cpp)
    target_compile_definitions(jolaunch_hooked PRIVATE "JO_LAUNCH_REAL=\"jolaunch_fake_real\"" JO_LAUNCHER_TESTHOOK=1)
  endif()
  set_target_properties(jolaunch_hooked PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/launchertest)
  jo_launcher_flags(jolaunch_hooked)
  add_dependencies(launchertests jolaunch_fake_real jolaunch_hooked)
  if(UNIX AND NOT APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    add_executable(jolaunch_probe EXCLUDE_FROM_ALL ${JO_LAUNCHER_DIR}/probe_sse42.cpp)
    target_compile_options(jolaunch_probe PRIVATE -O2 -msse4.2 -mpopcnt)
    set_target_properties(jolaunch_probe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/launchertest AUTOMOC OFF)
    add_dependencies(launchertests jolaunch_probe)
  endif()
  # The launchers of the apps, which the test reads (the released ones, never the hooked one).
  foreach(l ${JO_LAUNCHERS})
    add_dependencies(launchertests ${l})
  endforeach()
endfunction()
