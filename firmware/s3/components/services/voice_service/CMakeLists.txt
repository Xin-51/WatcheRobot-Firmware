cmake_minimum_required(VERSION 3.10)

# 项目名称
project(voice_service_mock_test)

# C 标准
set(CMAKE_C_STANDARD 99)

# 源文件
set(SOURCES
    mock_test.c
)

# 生成可执行文件
add_executable(mock_test ${SOURCES})

# 链接数学库
target_link_libraries(mock_test m)

# 编译警告
target_compile_options(mock_test PRIVATE
    -Wall
    -Wextra
)