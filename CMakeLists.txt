cmake_minimum_required(VERSION 3.16)
project(SmoothNormals)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# FBX SDK 路径配置 - 可以通过以下方式指定：
# 1. 命令行: cmake -DFBX_SDK_PATH="C:/Path/To/FBX/SDK" ..
# 2. 环境变量: set FBX_SDK=C:\Path\To\FBX\SDK
# 3. 默认路径

if(DEFINED FBX_SDK_PATH)
    message(STATUS "Using FBX SDK from CMake variable: ${FBX_SDK_PATH}")
elseif(DEFINED ENV{FBX_SDK})
    set(FBX_SDK_PATH $ENV{FBX_SDK})
    message(STATUS "Using FBX SDK from environment variable: ${FBX_SDK_PATH}")
else()
    # 默认路径
    if(WIN32)
        set(FBX_SDK_PATH "C:/Program Files/Autodesk/FBX/FBX SDK/2020.3.9")
    else()
        set(FBX_SDK_PATH "/usr/local/FBX_SDK/2020.3.4")
    endif()
    message(STATUS "Using default FBX SDK path: ${FBX_SDK_PATH}")
endif()

# 查找 FBX SDK
find_path(FBX_INCLUDE_DIR fbxsdk.h
    PATHS ${FBX_SDK_PATH}/include
    DOC "FBX SDK include directory"
)

if(WIN32)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(FBX_LIB_DIR ${FBX_SDK_PATH}/lib/vs2019/x64)
        set(FBX_LIB_DIR_ALT ${FBX_SDK_PATH}/lib/x64/release)
    else()
        set(FBX_LIB_DIR ${FBX_SDK_PATH}/lib/vs2019/x86)
        set(FBX_LIB_DIR_ALT ${FBX_SDK_PATH}/lib/x86/release)
    endif()
    
    find_library(FBX_LIBRARY libfbxsdk.lib
        PATHS ${FBX_LIB_DIR} ${FBX_LIB_DIR_ALT}
        DOC "FBX SDK library"
    )
else()
    find_library(FBX_LIBRARY fbxsdk
        PATHS ${FBX_SDK_PATH}/lib/gcc4/x64/release
        DOC "FBX SDK library"
    )
endif()

if(NOT FBX_INCLUDE_DIR)
    message(FATAL_ERROR 
        "FBX SDK headers not found!\n"
        "Please install FBX SDK from: https://www.autodesk.com/developer-network/platform-technologies/fbx-sdk-2020-3\n"
        "Then set the path using one of these methods:\n"
        "  1. cmake -DFBX_SDK_PATH=\"C:/Path/To/FBX/SDK\" ..\n"
        "  2. set FBX_SDK=C:\\Path\\To\\FBX\\SDK (environment variable)\n"
        "Looked in: ${FBX_SDK_PATH}/include"
    )
endif()

if(NOT FBX_LIBRARY)
    message(FATAL_ERROR 
        "FBX SDK library not found!\n"
        "Looked in: ${FBX_LIB_DIR} and ${FBX_LIB_DIR_ALT}"
    )
endif()

message(STATUS "FBX SDK found:")
message(STATUS "  Include: ${FBX_INCLUDE_DIR}")
message(STATUS "  Library: ${FBX_LIBRARY}")

add_executable(smooth_normals main.cpp)

target_include_directories(smooth_normals PRIVATE ${FBX_INCLUDE_DIR})
target_link_libraries(smooth_normals ${FBX_LIBRARY})

if(WIN32)
    target_link_libraries(smooth_normals wininet ws2_32)
    
    # 获取 DLL 路径
    get_filename_component(FBX_LIB_DIR ${FBX_LIBRARY} DIRECTORY)
    set(FBX_DLL_PATH "${FBX_LIB_DIR}/libfbxsdk.dll")
    
    if(EXISTS ${FBX_DLL_PATH})
        # 复制 DLL 到输出目录
        add_custom_command(TARGET smooth_normals POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${FBX_DLL_PATH}"
            $<TARGET_FILE_DIR:smooth_normals>
        )
        message(STATUS "  DLL: ${FBX_DLL_PATH}")
    endif()
endif()

# 安装目标
install(TARGETS smooth_normals
    RUNTIME DESTINATION bin
)
