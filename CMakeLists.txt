cmake_minimum_required(VERSION 3.5)
project(my_muduo_server) 

# LIBRARY_OUTPUT_DIRECTORY是CMake内置变量，用来指定编译生成的库文件（.so/.dll/.a）的存放目录。PROJECT_SOURCE_DIR指定放在根目录的lib文件夹下面
set(LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/lib)

#设置调试信息，这行代码在原有编译选项的基础上，追加了 -g 选项，目的是让编译器生成带调试信息的可执行文件，这样你就可以用 gdb 等调试工具来调试程序。
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -std=c++11 -fPIC")

#定义参与编译的源代码文件
aux_source_directory(. SRC_LIST)
#编译动态库：用收集到的源文件编译生成名为libmymuduo.so的动态共享库。
add_library(mymuduo SHARED ${SRC_LIST})#mymuduo是要生成的动态库的名称