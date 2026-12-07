cmake_minimum_required(VERSION 3.15)
project(Backrooms LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Bundled third-party dependencies (all inside thirdparty/)
# ---------------------------------------------------------------------------
set(GLAD_DIR ${CMAKE_SOURCE_DIR}/thirdparty/glad)
set(GLFW_DIR ${CMAKE_SOURCE_DIR}/thirdparty/glfw-3.4.bin.WIN64)
set(GLM_DIR  ${CMAKE_SOURCE_DIR}/thirdparty/glm-1.0.1)

add_executable(backrooms
    src/main.cpp
    src/Shader.cpp
    src/Camera.cpp
    src/TextureGen.cpp
    src/Maze.cpp
    ${GLAD_DIR}/src/gl.c
)

target_include_directories(backrooms PRIVATE
    src
    ${GLAD_DIR}/include
    ${GLFW_DIR}/include
    ${GLM_DIR}
    ${CMAKE_SOURCE_DIR}/thirdparty      # stb_image_write.h
)

if(MSVC)
    # The bundled GLFW static lib was built against the DLL CRT (/MD), so
    # force the same runtime for every configuration to avoid link conflicts.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    target_compile_options(backrooms PRIVATE /utf-8)
    target_link_libraries(backrooms PRIVATE
        ${GLFW_DIR}/lib-vc2022/glfw3.lib
        opengl32 gdi32 user32 shell32
    )
else()
    target_link_libraries(backrooms PRIVATE glfw GL)
endif()

# Copy the shaders next to the executable so they are found at runtime
# (the program reads shaders/basic.vert and shaders/basic.frag from disk).
add_custom_command(TARGET backrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:backrooms>/shaders)
