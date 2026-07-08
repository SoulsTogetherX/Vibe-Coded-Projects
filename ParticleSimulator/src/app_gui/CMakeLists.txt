# GUI application: OpenGL renderer + Dear ImGui, built on GLFW.
# Enabled via -DPS_BUILD_APP=ON from the top-level project.
# Add -DPS_STATIC=ON to produce a single self-contained ps_gui.exe.

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
if(NOT EXISTS ${IMGUI_DIR}/imgui.cpp)
  message(FATAL_ERROR
    "Dear ImGui not found at ${IMGUI_DIR}. Vendor it there "
    "(git clone https://github.com/ocornut/imgui third_party/imgui).")
endif()

find_package(OpenGL REQUIRED)

# --- Dear ImGui as a static library (core + GLFW/OpenGL3 backends) ---------
# The GLFW/GL headers resolve from the MSYS2 UCRT64 default include path, and
# the ImGui OpenGL3 backend ships its own GL loader, so this library needs no
# link dependencies of its own (symbols resolve when ps_gui is linked).
add_library(imgui STATIC
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
  ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)

# --- application ----------------------------------------------------------
add_executable(ps_gui
  gui_main.cpp
  Renderer.cpp
  Gui.cpp
)
target_link_libraries(ps_gui PRIVATE ps_core imgui)

if(PS_STATIC)
  # Force the static GLFW/GLEW archives and bundle the runtime into one .exe.
  # Link order matters for static archives: GLEW/GLFW must precede opengl32/gdi32
  # so their unresolved GL/WGL symbols are satisfied by the libraries after them.
  target_compile_definitions(ps_gui PRIVATE GLEW_STATIC)
  target_link_options(ps_gui PRIVATE -static)
  target_link_libraries(ps_gui PRIVATE
    -l:libglew32.a -l:libglfw3.a OpenGL::GL gdi32 user32 shell32)
  message(STATUS "ps_gui: static single-executable build")
else()
  find_package(glfw3 CONFIG REQUIRED)
  find_package(GLEW REQUIRED)
  target_link_libraries(ps_gui PRIVATE glfw GLEW::GLEW OpenGL::GL)

  # Copy runtime DLLs next to the executable so it launches outside a MSYS2
  # shell (best-effort; ignored if the DLLs aren't found).
  foreach(dll glfw3 glew32)
    find_file(${dll}_DLL NAMES ${dll}.dll PATHS ENV PATH)
    if(${dll}_DLL)
      add_custom_command(TARGET ps_gui POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${${dll}_DLL}" "$<TARGET_FILE_DIR:ps_gui>")
    endif()
  endforeach()
endif()
