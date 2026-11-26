cmake_minimum_required(VERSION 3.20)
project(ResQFlow VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    add_definitions(-D_WIN32_WINNT=0x0A00)
endif()

find_package(mongocxx CONFIG REQUIRED)
find_package(bsoncxx CONFIG REQUIRED)
find_package(httplib CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

include_directories(${CMAKE_SOURCE_DIR}/backend)

file(GLOB_RECURSE SOURCES
    "backend/*.cpp"
)

add_executable(ResQFlowServer ${SOURCES})

target_link_libraries(ResQFlowServer PRIVATE
    mongo::mongocxx_shared
    mongo::bsoncxx_shared
    httplib::httplib
    nlohmann_json::nlohmann_json
)