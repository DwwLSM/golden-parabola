cmake_minimum_required(VERSION 3.24)
project(GoldenParabola VERSION 0.1.15.1 LANGUAGES C CXX)

# ==============================================================================
# Build Options
# ==============================================================================
option(GP_BUILD_APP "Build the graphical desktop/web application" ON)
option(GP_BUILD_TESTS "Build headless deterministic core unit tests" ON)
option(GP_ENABLE_CPP26 "Opportunistically enable C++26 compiler flags when supported" OFF)
option(GP_ENABLE_IMGUI "Enable Dear ImGui live physics tuning panel (Dev builds only)" OFF)

if(EMSCRIPTEN)
    set(GP_ENABLE_IMGUI OFF CACHE BOOL "ImGui stripped on Web builds" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CheckCXXCompilerFlag)

if(GP_ENABLE_CPP26)
    if(MSVC)
        check_cxx_compiler_flag("/std:c++latest" GP_HAS_CPP26_FLAG)
        if(GP_HAS_CPP26_FLAG)
            add_compile_options(/std:c++latest)
            add_compile_definitions(GP_CPP26_REQUESTED=1)
        endif()
    else()
        check_cxx_compiler_flag("-std=c++26" GP_HAS_CPP26_FLAG)
        if(GP_HAS_CPP26_FLAG)
            add_compile_options(-std=c++26)
            add_compile_definitions(GP_CPP26_REQUESTED=1)
        endif()
    endif()
endif()

# ==============================================================================
# Pinned Third-Party Dependencies
# ==============================================================================
add_subdirectory(third_party)

# ==============================================================================
# Headless Deterministic Core Library (Zero SDL / Zero GL / Zero Audio Libs)
# ==============================================================================
add_library(gp_core INTERFACE)
target_include_directories(gp_core INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(gp_core INTERFACE
    nlohmann_json::nlohmann_json
)
target_compile_definitions(gp_core INTERFACE
    JSON_NOEXCEPTION=1
    GP_VERSION_STRING="${PROJECT_VERSION}"
)

if(MSVC)
    target_compile_options(gp_core INTERFACE /utf-8 /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor)
    target_compile_definitions(gp_core INTERFACE _CRT_SECURE_NO_WARNINGS=1)
else()
    target_compile_options(gp_core INTERFACE -fno-exceptions -Wall -Wextra -Wpedantic)
endif()

# ==============================================================================
# Headless Unit Tests & 50-Round Stress Verifier
# ==============================================================================
if(GP_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_executable(gp_tests
        tests/test_main.cpp
        tests/test_core.cpp
        src/app/comic_con/comic_con_hall.cpp
        src/app/comic_con/comic_con_zones.cpp
        src/app/mega_venues/interior_mapping.cpp
        src/app/mega_venues/mega_venue_graphics.cpp
        src/app/mega_venues/mega_school.cpp
        src/app/mega_venues/mega_nightclub.cpp
        src/app/mega_venues/mega_office.cpp
        src/app/urban_circuit/urban_circuit_builder.cpp
    )
    target_link_libraries(gp_tests PRIVATE gp_core gp_doctest gp_stb)
    target_compile_definitions(gp_tests PRIVATE
        DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS
        GP_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    )
    if(MSVC)
        target_link_options(gp_tests PRIVATE /STACK:8388608)
    else()
        target_compile_options(gp_tests PRIVATE -fno-exceptions)
    endif()
    add_test(NAME gp_core_tests COMMAND gp_tests)
endif()

# ==============================================================================
# Graphical Application (Desktop: Win/Linux/macOS + Web: Emscripten/WebGL2)
# ==============================================================================
if(GP_BUILD_APP)
    add_executable(golden_parabola
        src/app/main.cpp
        src/app/comic_con/comic_con_hall.cpp
        src/app/comic_con/comic_con_zones.cpp
        src/app/mega_venues/interior_mapping.cpp
        src/app/mega_venues/mega_venue_graphics.cpp
        src/app/mega_venues/mega_school.cpp
        src/app/mega_venues/mega_nightclub.cpp
        src/app/mega_venues/mega_office.cpp
        src/app/urban_circuit/urban_circuit_builder.cpp
    )
    target_link_libraries(golden_parabola PRIVATE
        gp_core
        SDL3::SDL3
        gp_miniaudio
        gp_stb
    )

    if(GP_ENABLE_IMGUI AND TARGET gp_imgui)
        target_link_libraries(golden_parabola PRIVATE gp_imgui)
        target_compile_definitions(golden_parabola PRIVATE GP_HAS_IMGUI=1)
    else()
        target_compile_definitions(golden_parabola PRIVATE GP_HAS_IMGUI=0)
    endif()

    if(EMSCRIPTEN)
        target_compile_definitions(golden_parabola PRIVATE GP_PLATFORM_WEB=1)
        set_target_properties(golden_parabola PROPERTIES SUFFIX ".js")
        target_link_options(golden_parabola PRIVATE
            -sUSE_WEBGL2=1
            -sFULL_ES3=1
            -sMIN_WEBGL_VERSION=2
            -sMAX_WEBGL_VERSION=2
            -sALLOW_MEMORY_GROWTH=1
            -sINITIAL_MEMORY=33554432
            -sSTACK_SIZE=1048576
            -sSTACK_OVERFLOW_CHECK=2
            -sENVIRONMENT=web
            "-sEXPORTED_FUNCTIONS=['_main','_malloc','_free','_gp_web_is_ready','_gp_web_trigger_door_open','_gp_web_set_url_params','_gp_web_on_pointer_lock_changed','_gp_web_on_pointer_lock_lost','_gp_web_resume_from_pause','_gp_web_open_pause','_gp_web_set_touch_mode','_gp_web_set_touch_move','_gp_web_add_touch_look','_gp_web_trigger_interact','_gp_web_toggle_crouch','_gp_web_get_card_rgba','_gp_web_get_card_width','_gp_web_get_card_height','_gp_web_get_share_query','_gp_web_get_hud_json','_gp_web_set_locale','_gp_web_set_audio_volumes','_gp_web_set_mouse_sensitivity','_gp_web_set_stream_skin','_gp_web_set_theme','_gp_web_start_daily_toilet','_gp_web_close_modal','_gp_web_select_drink','_gp_web_trigger_ad_result','_gp_web_toggle_portrait','_gp_web_request_rush','_gp_web_interact_vending','_gp_web_interact_mirror','_gp_web_interact_board','_gp_web_interact_door','_gp_web_interact_sink','_gp_web_grab_tissue','_gp_web_stick_tissue','_gp_web_interact_stall','_gp_web_click_piano_key','_gp_web_open_piano_rhythm','_gp_web_piano_lane_hit','_gp_web_piano_select_song','_gp_web_force_floor_plan','_gp_web_force_venue_edition','_gp_web_debug_enable_auntie','_gp_web_talk_auntie','_gp_web_reply_auntie','_gp_web_debug_move_door_frame','_gp_web_debug_move_door_frame_3d','_gp_web_collect_exterior_pickup','_gp_web_talk_bunny_girl','_gp_web_reply_bunny_girl','_gp_web_set_hud_top_inset','_gp_web_force_bunny_variant','_gp_web_force_bunny_config','_gp_web_force_school_config','_gp_web_talk_school_npc','_gp_web_reply_school_npc','_gp_web_interact_school_locker','_gp_web_interact_hand_dryer','_gp_web_talk_coser','_gp_web_reply_coser','_gp_web_toggle_vehicle','_gp_web_reset_vehicle','_gp_web_set_anomaly_level','_gp_web_discover_urban_clue','_gp_web_trigger_dawn_ascension','_gp_web_talk_succubus','_gp_web_reply_succubus','_gp_web_restart_round','_gp_web_request_rescue','_gp_web_restart_next_round','_gp_studio_select_character','_gp_studio_set_character_options','_gp_studio_set_face_variant','_gp_studio_set_geom_params','_gp_studio_set_custom_params','_gp_studio_reset_custom_params','_gp_studio_set_pose_params','_gp_studio_apply_pose_preset','_gp_studio_reset_pose','_gp_studio_set_shader_params','_gp_studio_set_camera_preset','_gp_studio_orbit','_gp_studio_pan','_gp_studio_zoom','_gp_studio_set_viewport','_gp_studio_reset_defaults','_gp_studio_list_characters_json','_gp_studio_get_roster_json','_gp_studio_get_stats_json']"
            "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString','stringToUTF8','HEAPU8']"
            --preload-file "${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets"
        )
        add_custom_command(TARGET golden_parabola POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
                "$<TARGET_FILE_DIR:golden_parabola>/character"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html"
                "$<TARGET_FILE_DIR:golden_parabola>/index.html"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/web/character.html"
                "$<TARGET_FILE_DIR:golden_parabola>/character/index.html"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/web/robots.txt"
                "$<TARGET_FILE_DIR:golden_parabola>/robots.txt"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/gp_ui_subset.ttf"
                "$<TARGET_FILE_DIR:golden_parabola>/gp_ui_subset.ttf"
        )
    else()
        if(WIN32)
            target_compile_definitions(golden_parabola PRIVATE GP_PLATFORM_WINDOWS=1 NOMINMAX WIN32_LEAN_AND_MEAN)
            target_link_libraries(golden_parabola PRIVATE opengl32)
            if(MSVC)
                target_link_options(golden_parabola PRIVATE /STACK:8388608)
            endif()
            # Release builds have no black console window
            set_target_properties(golden_parabola PROPERTIES
                WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
            )
        elseif(APPLE)
            target_compile_definitions(golden_parabola PRIVATE GP_PLATFORM_MACOS=1 GL_SILENCE_DEPRECATION)
            find_library(OPENGL_FRAMEWORK OpenGL REQUIRED)
            find_library(COREAUDIO_FRAMEWORK CoreAudio REQUIRED)
            find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox REQUIRED)
            find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
            target_link_libraries(golden_parabola PRIVATE
                ${OPENGL_FRAMEWORK}
                ${COREAUDIO_FRAMEWORK}
                ${AUDIOTOOLBOX_FRAMEWORK}
                ${COREFOUNDATION_FRAMEWORK}
            )
        else()
            target_compile_definitions(golden_parabola PRIVATE GP_PLATFORM_LINUX=1)
            find_package(OpenGL REQUIRED)
            find_package(Threads REQUIRED)
            target_link_libraries(golden_parabola PRIVATE OpenGL::GL Threads::Threads dl m)
        endif()

        # Copy assets next to desktop executable for portable execution
        add_custom_command(TARGET golden_parabola POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/assets"
                "$<TARGET_FILE_DIR:golden_parabola>/assets"
        )
    endif()
endif()
