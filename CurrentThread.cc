#include "CurrentThread.h"

namespace CurrentThread{//命名空间
    
   __thread int t_cachedTid=0;
   void cacheTid(){
    if(t_cachedTid==0){
        //通过Linux系统调用，获取当前线程的tid值
       //::syscall(SYS_gettid)：调用内核接口拿真实 tid；
      //static_cast<pid_t>：安全转换为线程 ID 标准类型；
        t_cachedTid=static_cast<pid_t>(::syscall(SYS_gettid));
    }
   }
}