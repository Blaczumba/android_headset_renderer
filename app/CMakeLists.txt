cmake_minimum_required(VERSION 3.14)
include(FetchContent)

project(AndroidAppBejzakEngine)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
# Gradle builds the debug variant as Debug and the release variant as RelWithDebInfo.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    # No optimizations, full debug info and the runtime checks of the C++ standard library.
    set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -O0 -g")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0 -g")
    add_compile_definitions(_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG)
else()
    # Every headset with Android 12L (minSdk 32) or newer that we target supports ARMv8.2.
    # The flags are also used while linking, which is when LTO generates the code.
    string(APPEND CMAKE_C_FLAGS " -march=armv8.2-a")
    string(APPEND CMAKE_CXX_FLAGS " -march=armv8.2-a")
    string(APPEND CMAKE_C_FLAGS_RELWITHDEBINFO " -O3")
    string(APPEND CMAKE_CXX_FLAGS_RELWITHDEBINFO " -O3")

    # Only ANativeActivity_onCreate has to be exported. Hiding the rest lets LTO remove unused code.
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,--icf=safe")
endif()

add_definitions(-DSPDLOG_USE_STD_FORMAT)

add_compile_definitions(TEXTURES_PATH="textures/")
add_compile_definitions(MODELS_PATH="models/")

add_library(NativeAppGlue STATIC ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)
target_include_directories(NativeAppGlue PUBLIC ${ANDROID_NDK}/sources/android/native_app_glue)

find_package(OpenXR REQUIRED CONFIG)

add_subdirectory(bejzak_engine)

set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate")

add_library(${PROJECT_NAME} SHARED main.cpp permission_request.h permission_request.cpp)

set(SHADER_COMPILE_SCRIPT
        "${PROJECT_SOURCE_DIR}/compile_shaders.sh")

file(CHMOD ${SHADER_COMPILE_SCRIPT} PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ)

add_custom_target(
        CompileShaders
        COMMAND ${SHADER_COMPILE_SCRIPT}
        COMMENT "Compiling shaders...")

add_dependencies(${PROJECT_NAME} CompileShaders)

target_compile_definitions(${PROJECT_NAME} PRIVATE XR_USE_PLATFORM_ANDROID
        XR_USE_GRAPHICS_API_VULKAN
        VK_USE_PLATFORM_ANDROID_KHR)

target_link_libraries(${PROJECT_NAME}
        NativeAppGlue
        android
        BejzakEngine
        spdlog
        OpenXR::openxr_loader
)
