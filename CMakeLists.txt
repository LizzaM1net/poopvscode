cmake_minimum_required(VERSION 3.20)

project(poopvscode VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(poopvscode_rapidjson INTERFACE)
target_include_directories(poopvscode_rapidjson INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/rapidjson/include
)
target_compile_definitions(poopvscode_rapidjson INTERFACE RAPIDJSON_HAS_STDSTRING=1)

# Generate embedded files using xxd
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/package_json.h
    COMMAND xxd -i -n package_json ${CMAKE_CURRENT_SOURCE_DIR}/extension/package.json > package_json.h
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/extension/package.json
)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/extension_js.h
    COMMAND xxd -i -n extension_js ${CMAKE_CURRENT_SOURCE_DIR}/extension/extension.js > extension_js.h
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/extension/extension.js
)

add_custom_target(embedded_files
    DEPENDS
        ${CMAKE_CURRENT_BINARY_DIR}/package_json.h
        ${CMAKE_CURRENT_BINARY_DIR}/extension_js.h
)

add_executable(poopvscode
    src/main.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/package_json.h
    ${CMAKE_CURRENT_BINARY_DIR}/extension_js.h
)

add_dependencies(poopvscode embedded_files)

target_include_directories(poopvscode PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(poopvscode PRIVATE poopvscode_rapidjson)