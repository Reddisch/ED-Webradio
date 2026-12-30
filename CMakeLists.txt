cmake_minimum_required(VERSION 3.20)
project(EDWebradio VERSION 1.1.0 LANGUAGES CXX RC)
set(EDWR_SUFFIX "-beta2")  # empty for a stable release

if(NOT WIN32)
  message(FATAL_ERROR "ED Webradio is Windows-only (D3D11, Media Foundation, WinHTTP).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
# Third-party dependencies (downloaded once at configure time, pinned versions)
# ---------------------------------------------------------------------------
set(JSON_VERSION  "v3.11.3"  CACHE STRING "nlohmann/json tag")
set(IMGUI_VERSION "v1.91.9b" CACHE STRING "Dear ImGui tag")
set(DEPS_DIR "${CMAKE_BINARY_DIR}/_deps")

function(fetch_file url dest)
  if(NOT EXISTS "${dest}")
    message(STATUS "Downloading ${url}")
    foreach(attempt 1 2 3)
      file(DOWNLOAD "${url}" "${dest}.part" STATUS st TLS_VERIFY ON)
      list(GET st 0 code)
      if(code EQUAL 0)
        break()
      endif()
      file(REMOVE "${dest}.part")
      message(STATUS "  attempt ${attempt} failed (${st})")
      execute_process(COMMAND ${CMAKE_COMMAND} -E sleep 5)
    endforeach()
    if(NOT code EQUAL 0)
      message(FATAL_ERROR "Download failed: ${url} (${st})")
    endif()
    file(RENAME "${dest}.part" "${dest}")
  endif()
endfunction()

set(JSON_DIR "${DEPS_DIR}/json-${JSON_VERSION}")
fetch_file("https://raw.githubusercontent.com/nlohmann/json/${JSON_VERSION}/single_include/nlohmann/json.hpp"
           "${JSON_DIR}/include/nlohmann/json.hpp")

set(IMGUI_RAW "https://raw.githubusercontent.com/ocornut/imgui/${IMGUI_VERSION}")
set(IMGUI_DIR "${DEPS_DIR}/imgui-${IMGUI_VERSION}")
foreach(f imgui.cpp imgui.h imgui_internal.h imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp imconfig.h
          imstb_rectpack.h imstb_textedit.h imstb_truetype.h LICENSE.txt
          backends/imgui_impl_win32.cpp backends/imgui_impl_win32.h
          backends/imgui_impl_dx11.cpp backends/imgui_impl_dx11.h
          misc/cpp/imgui_stdlib.cpp misc/cpp/imgui_stdlib.h)
  fetch_file("${IMGUI_RAW}/${f}" "${IMGUI_DIR}/${f}")
endforeach()
add_library(imgui STATIC
  "${IMGUI_DIR}/imgui.cpp" "${IMGUI_DIR}/imgui_draw.cpp" "${IMGUI_DIR}/imgui_tables.cpp"
  "${IMGUI_DIR}/imgui_widgets.cpp" "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
  "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp" "${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp")
target_include_directories(imgui PUBLIC "${IMGUI_DIR}" "${IMGUI_DIR}/backends" "${IMGUI_DIR}/misc/cpp")
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)

# ---------------------------------------------------------------------------
# The app
# ---------------------------------------------------------------------------
add_executable(EDWebradio WIN32
  src/main.cpp
  src/App.cpp
  src/Ui.cpp
  src/Player.cpp
  src/SpatialPlayer.cpp
  src/VrSpeaker.cpp
  src/Http.cpp
  src/Icy.cpp
  src/RadioBrowser.cpp
  src/Config.cpp
  src/Hotkeys.cpp
  src/Duck.cpp
  src/Joystick.cpp
  src/Media.cpp
  src/Log.cpp
  resources/app.rc
)
target_include_directories(EDWebradio PRIVATE src "${JSON_DIR}/include")
target_compile_definitions(EDWebradio PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
  EDWR_VERSION="${PROJECT_VERSION}${EDWR_SUFFIX}")
target_compile_options(EDWebradio PRIVATE /W4 /utf-8 /permissive- /bigobj /EHsc)
target_link_libraries(EDWebradio PRIVATE imgui
  d3d11 dxgi winhttp windowsapp ole32 shell32 dwmapi winmm advapi32 windowscodecs shcore)
target_link_options(EDWebradio PRIVATE /MANIFEST:NO)  # own manifest in app.rc
set_target_properties(EDWebradio PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")

install(TARGETS EDWebradio RUNTIME DESTINATION .)
install(FILES resources/speaker/speaker.png DESTINATION speaker)  # picture for the loudspeaker in VR
install(FILES README.md README.de.md LICENSE DESTINATION .)
install(FILES "${IMGUI_DIR}/LICENSE.txt" DESTINATION licenses RENAME imgui-LICENSE.txt)
