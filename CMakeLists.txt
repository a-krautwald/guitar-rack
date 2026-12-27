cmake_minimum_required(VERSION 3.22)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(GuitarRack VERSION 0.15.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GUITAR_RACK_BUILD_APP "Build the app (needs JUCE)" ON)
set(JUCE_PATH "" CACHE PATH "Existing JUCE checkout. Downloaded when empty.")

# The signal processing has no JUCE dependency, so its tests build in seconds.
enable_testing()
add_executable(dsp_tests tests/dsp_tests.cpp)
target_include_directories(dsp_tests PRIVATE src)
add_test(NAME dsp_tests COMMAND dsp_tests)

if(GUITAR_RACK_BUILD_APP)
    if(JUCE_PATH)
        add_subdirectory("${JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a # 9.0.7. A tag could be moved to other code
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    # JUCE and the window are compiled once and shared by the app and its tests.
    juce_add_binary_data(rack_fonts SOURCES
        assets/fonts/BarlowCondensed-SemiBold.ttf
        assets/fonts/NewRocker-Regular.ttf
        assets/fonts/PermanentMarker-Regular.ttf)
    add_library(rack_app STATIC src/app/MainComponent.cpp src/app/MidiMap.cpp src/app/MidiMapper.cpp src/app/Look.cpp src/app/Presets.cpp src/app/TempoStrip.cpp src/app/UpdatePanel.cpp src/app/Updater.cpp)
    target_link_libraries(rack_app
        PRIVATE
            rack_fonts
            juce::juce_audio_utils
            juce::juce_cryptography
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    target_compile_definitions(rack_app
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_ASIO=1
            JUCE_APPLICATION_NAME_STRING="Guitar Rack"
            JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
        INTERFACE
            $<TARGET_PROPERTY:rack_app,COMPILE_DEFINITIONS>)
    target_include_directories(rack_app
        PUBLIC src
        INTERFACE $<TARGET_PROPERTY:rack_app,INCLUDE_DIRECTORIES>)

    juce_add_gui_app(GuitarRack
        PRODUCT_NAME "Guitar Rack"
        COMPANY_NAME "Guitar Rack")
    target_sources(GuitarRack PRIVATE src/app/Main.cpp)
    target_link_libraries(GuitarRack PRIVATE rack_app)
    if(MSVC)
        # Windows' own DLLs come from System32 only, so that a planted one next to the app isn't loaded.
        target_link_options(GuitarRack PRIVATE /DEPENDENTLOADFLAG:0x800)
    endif()

    # Runs the real window against simulated soundcards.
    juce_add_console_app(app_tests)
    target_sources(app_tests PRIVATE tests/app_tests.cpp)
    target_link_libraries(app_tests PRIVATE rack_app)
    add_test(NAME app_tests COMMAND app_tests)

    # Has the real app replaced while it's running, by a package as it's published.
    juce_add_console_app(update_tests)
    target_sources(update_tests PRIVATE tests/update_tests.cpp)
    target_link_libraries(update_tests PRIVATE rack_app)

    # Renders the window to a PNG with a synthetic guitar signal running through it.
    juce_add_console_app(ui_snapshot)
    target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp)
    target_link_libraries(ui_snapshot PRIVATE rack_app)
endif()
