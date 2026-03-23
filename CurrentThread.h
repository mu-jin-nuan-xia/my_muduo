//为当前线程写入tid_
#pragma once
#include <unistd.h>
#include <sys/syscall.h>
namespace CurrentThread{//命名空间
    //如何获取当前线程tid代码：tid是线程 ID，是操作系统给每个线程分配的唯一标识。
    
    /*
    extern:声明变量「具有外部链接属性」—— 变量的定义在其他文件（如 .cpp）中，当前文件（如 .h）仅声明 “这个变量存在”，避免重复定义。
    _thread 变量是「编译器 + 操作系统」为每个线程创建该变量的独立实例（副本），并将这些实例存储在每个线程专属的 TLS（线程局部存储）区域中。
    t_cachedTid用于存储线程的tid(线程ID)。
    */

    /*tid用于判断是否在当前线程执行
    1. tid为什么用内联函数？
    函数体只有 1 次系统调用，执行时间是纳秒级。
    但一次普通函数调用（压栈、保存现场、跳转、恢复）的开销，可能比执行函数体本身还大。
    在高并发场景（比如 muduo 网络库）里，tid 会被高频调用（日志、线程状态检查、调试打印），每次调用多几十纳秒，累积起来就是巨大的性能损耗。
    内联后，编译器直接把代码 “贴” 到调用处，完全消除函数调用开销，让 tid 获取变成原生指令，速度最快。
    */
    extern __thread int t_cachedTid;
    void cacheTid();
    inline int tid(){//内联函数
        if(__builtin_expect(t_cachedTid==0,0)){//还没有获取当前线程ID
            cacheTid();//获取线程ID
        }
        return t_cachedTid;
    }
}