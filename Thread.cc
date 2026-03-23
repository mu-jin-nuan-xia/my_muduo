#include "Thread.h"
#include "CurrentThread.h"
#include <semaphore.h>
 std::atomic_int Thread::numCreated_(0);
Thread::Thread(ThreadFunc func, const std::string &name )
    :started_(false)
    ,joined_(false)
    ,tid_(0)
    ,func_(std::move(func))//需要执行的线程函数
    ,name_(name)
    {
        setDefaultName();//为线程设置名称
    }
   Thread:: ~Thread()
   {
    if(started_&&!joined_){//判断当前是工作线程还是分离线程
        /*
        线程分离:让线程退出后，内核自动回收它的所有资源（栈、线程 ID、退出状态等），无需主线程调用 pthread_join 等待 / 回收。
        1. 如果线程是可结合态，退出后没调用 pthread_join，会变成「僵尸线程」—— 占用系统的线程 ID 资源
        线程分离 = 解除「创建线程」对「被创建线程」的 “资源回收义务”—— 原本创建线程必须调用 
        pthread_join 才能回收被创建线程的资源，分离后这个义务被 “转移给内核”，内核自动回收。
        */
        thread_->detach();//thread类提供的设置线程分离的方法    
    }
   }

   /*
   启动一个新线程，让新线程执行预设的业务函数 func_()，同时通过信号量（sem）强制同步，
   确保主线程（调用 start() 的线程）必须等新线程完成 tid_（线程 ID）的赋值后，才能继续执行，避免获取到未初始化的 tid。
   */
  /*
  为什么需要信号量？
新线程的 tid_ = CurrentThread::tid() 是在新线程内部执行的，如果没有同步，
主线程可能在新线程还没执行到这行代码时就继续运行，此时 tid_ 还是初始值 0，获取到错误的 tid。
  */
    void Thread::start()//一个thread对象，记录的就是一个新线程的详细信息
    {
        started_=true;//标记当前 Thread 对象对应的线程已启动
        sem_t sem;//定义一个无名信号量（用于线程间同步）
        sem_init(&sem,false,0);
        //[&](){}---- 线程要执行的 lambda 表达式
        //开启线程
        thread_= std::shared_ptr<std::thread>(new std::thread([&](){
            //获取线程的tid地址
            tid_=CurrentThread::tid();
            func_();//开启一个新线程，专门执行线程函数
        }));
        //这里必须等待获取上面新创建的线程的tid值
        sem_wait(&sem);
    }
    //主线程 / 管理线程等待子线程执行完,join() 的线程（通常是创建子线程的主线程）会阻塞，直到对应的子线程完全退出；同时，join() 会回收子线程的资源（避免僵尸线程）
    void Thread::join()
    {
        joined_=true;
        thread_->join();
    }


   
 

 
    void Thread::setDefaultName(){//为线程设置名称
        int num=++numCreated_;
        if(name_.empty())
        {
            char buf[32]={0};
            snprintf(buf,sizeof buf, "Thread%d",num);
            name_=buf;
        }    
    }





  