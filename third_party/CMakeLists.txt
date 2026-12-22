include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

# 1. nlohmann/json — Pinned to Release Tag v3.12.0 (MIT)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE
)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)

# 2. stb — Pinned to exact Commit SHA (MIT / Public Domain)
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
)
FetchContent_MakeAvailable(stb)
add_library(gp_stb INTERFACE)
target_include_directories(gp_stb INTERFACE "${stb_SOURCE_DIR}")

# 3. doctest — Pinned to Release Tag v2.5.3 (MIT), Tests only
if(GP_BUILD_TESTS AND NOT EMSCRIPTEN)
    set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
    set(DOCTEST_WITH_MAIN_IN_STATIC_LIB OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        doctest
        GIT_REPOSITORY https://github.com/doctest/doctest.git
        GIT_TAG v2.5.3
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(doctest)
    add_library(gp_doctest INTERFACE)
    target_include_directories(gp_doctest INTERFACE "${doctest_SOURCE_DIR}/doctest")
endif()

# 4. Graphical App Dependencies (SDL3 + miniaudio + optional Dev-only Dear ImGui)
if(GP_BUILD_APP)
    # miniaudio — Pinned to Release Tag 0.11.26 (MIT-0 / Public Domain)
    # Expose header-only interface gp_miniaudio so main.cpp controls MINIAUDIO_IMPLEMENTATION & MA_NO_* trims
    set(MINIAUDIO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(MINIAUDIO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        miniaudio
        GIT_REPOSITORY https://github.com/mackron/miniaudio.git
        GIT_TAG 0.11.26
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(miniaudio)
    add_library(gp_miniaudio INTERFACE)
    target_include_directories(gp_miniaudio INTERFACE "${miniaudio_SOURCE_DIR}")

    # SDL3 — Pinned to Release Tag release-3.4.22 (zlib)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.22
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(SDL3)

    # Dear ImGui — Pinned to Release Tag v1.93.1 (MIT), Dev builds ONLY
    if(GP_ENABLE_IMGUI AND NOT EMSCRIPTEN)
        FetchContent_Declare(
            imgui
            GIT_REPOSITORY https://github.com/ocornut/imgui.git
            GIT_TAG v1.93.1
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(imgui)
        add_library(gp_imgui STATIC
            "${imgui_SOURCE_DIR}/imgui.cpp"
            "${imgui_SOURCE_DIR}/imgui_draw.cpp"
            "${imgui_SOURCE_DIR}/imgui_tables.cpp"
            "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
            "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
            "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
        )
        target_include_directories(gp_imgui PUBLIC
            "${imgui_SOURCE_DIR}"
            "${imgui_SOURCE_DIR}/backends"
        )
        target_link_libraries(gp_imgui PUBLIC SDL3::SDL3)
    endif()
endif()
