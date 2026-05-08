cmake_minimum_required(VERSION 3.10)
project(media_scanner LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(media_scanner main.cpp)

# Требуется для std::thread
find_package(Threads REQUIRED)
target_link_libraries(media_scanner Threads::Threads)