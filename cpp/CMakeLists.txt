cmake_minimum_required(VERSION 3.20)
project(SensorSystem VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -pthread")

include(FetchContent)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

add_executable(sensor_node sensor_node/main.cpp)
target_include_directories(sensor_node PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(sensor_node PRIVATE nlohmann_json::nlohmann_json)

add_executable(aggregator aggregator/main.cpp)
target_include_directories(aggregator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(aggregator PRIVATE nlohmann_json::nlohmann_json)
