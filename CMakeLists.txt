cmake_minimum_required(VERSION 3.22)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(GuitarRack VERSION 0.1.0 LANGUAGES C CXX)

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
            GIT_TAG 9.0.7
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    function(guitar_rack_configure target)
        target_include_directories(${target} PRIVATE src)
        target_compile_definitions(${target} PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_ASIO=1
            JUCE_APPLICATION_NAME_STRING="Guitar Rack"
            JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
        target_link_libraries(${target} PRIVATE
            juce::juce_audio_utils
            juce::juce_gui_extra
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    endfunction()

    juce_add_gui_app(GuitarRack
        PRODUCT_NAME "Guitar Rack"
        COMPANY_NAME "Guitar Rack")
    target_sources(GuitarRack PRIVATE src/app/Main.cpp src/app/MainComponent.cpp)
    guitar_rack_configure(GuitarRack)

    # Renders the window to a PNG with a synthetic guitar signal running through it.
    juce_add_console_app(ui_snapshot)
    target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp src/app/MainComponent.cpp)
    guitar_rack_configure(ui_snapshot)
endif()
