cmake_minimum_required(VERSION 3.20)
project(AimHighKeepOn LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(AimHighKeepOn WIN32
    src/main.cpp
    src/tray.cpp
    src/menu.cpp
    src/menu_draw.cpp
    src/reminder.cpp
    src/tips.cpp
    src/autostart.cpp
    src/identity.cpp
    src/settings.cpp
    resources/app.rc
)

target_include_directories(AimHighKeepOn PRIVATE src)

# C++/WinRT：用来发和 Cursor / VS Code 同类的 Windows Toast
if(NOT CPPWINRT_INCLUDE)
    file(GLOB _cppwinrt_candidates
        "C:/Program Files (x86)/Windows Kits/10/Include/*/cppwinrt")
    list(SORT _cppwinrt_candidates)
    list(REVERSE _cppwinrt_candidates)
    foreach(_dir IN LISTS _cppwinrt_candidates)
        if(EXISTS "${_dir}/winrt/base.h")
            set(CPPWINRT_INCLUDE "${_dir}")
            break()
        endif()
    endforeach()
endif()
if(NOT EXISTS "${CPPWINRT_INCLUDE}/winrt/base.h")
    message(FATAL_ERROR "C++/WinRT headers not found")
endif()
target_include_directories(AimHighKeepOn PRIVATE "${CPPWINRT_INCLUDE}")

target_compile_definitions(AimHighKeepOn PRIVATE UNICODE _UNICODE)

target_link_libraries(AimHighKeepOn PRIVATE user32 shell32 advapi32 gdi32 gdiplus msimg32 ole32 propsys windowsapp runtimeobject)

add_custom_command(TARGET AimHighKeepOn POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/resources/toast-images"
        "$<TARGET_FILE_DIR:AimHighKeepOn>/toast-images"
    COMMENT "Copy toast group images next to AimHighKeepOn.exe")

if(MSVC)
    target_compile_options(AimHighKeepOn PRIVATE /W4 /permissive- /utf-8)
    target_compile_options(AimHighKeepOn PRIVATE $<$<COMPILE_LANGUAGE:RC>:/c65001>)
endif()
