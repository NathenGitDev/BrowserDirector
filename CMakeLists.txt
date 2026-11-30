cmake_minimum_required(VERSION 3.20)
project(BrowserDirector VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(browserdirector_engine
    src/engine.cpp
    src/url.cpp
    src/html/tokenizer.cpp
    src/html/dom.cpp
    src/html/parser.cpp
)
target_include_directories(browserdirector_engine PUBLIC include)
target_compile_features(browserdirector_engine PUBLIC cxx_std_20)

add_executable(browserdirector app/main.cpp)
target_link_libraries(browserdirector PRIVATE browserdirector_engine)

if(MSVC)
    target_compile_options(browserdirector_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(browserdirector_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(browserdirector_tests tests/html_parser_tests.cpp)
    target_link_libraries(browserdirector_tests PRIVATE browserdirector_engine)
    add_test(NAME browserdirector_tests COMMAND browserdirector_tests)
endif()
