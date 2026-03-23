/*
1.管理主事件循环（mainLoop），通过Acceptor监听客户端连接；
2.管理事件循环线程池（EventLoopThreadPool），将新连接分发到子循环（subLoop）处理；
3.维护所有已建立的 TCP 连接，支持连接的创建、销毁；
4.提供回调接口（连接、消息、写完成等），让用户自定义业务逻辑；
5.支持端口复用等网络配置。
*/
#pragma once
#include "EventLoop.h"
#include "Acceptor.h"
#include "InetAddress.h"
#include "noncopyable.h"
#include <atomic>
#include <functional>
#include <string>
#include <unordered_map>

// 对外的服务器编程使用的类
class TcpServer : noncopyable
{
public:
void newConnetion(int sockfd, const InetAddress &peerAddr);

void removeConnection(const TcpConnectionPtr &conn);

void removeConnectionInLoop(const TcpConnectionPtr &conn);

using ThreadInitCallback = std::function<void(EventLoop*)>;

    enum Option //表示是否对端口可重用
    {
        kNoReusePort,// 不复用端口
        kReusePort,// 复用端口（解决TIME_WAIT占用端口问题）
    };
    /*
loop：主事件循环（mainLoop），由用户传入，负责运行Acceptor监听连接；
listenAddr：服务器监听的 IP + 端口；
nameArg：服务器名称（用于日志 / 调试）；
option：是否复用端口（网络编程优化选项）
    */
TcpServer(EventLoop *loop,
           const InetAddress &ListenAddr,
           const std::string& nameArg,
           Option option = kNoReusePort);
           //负责释放Acceptor、线程池等资源，关闭监听套接字。
~TcpServer();


//设置回调
void setThreadInitCallback(const ThreadInitCallback& cb){ threadInitCallback_ = cb; }

void setConnectionCallback(const ConnectionCallback &cb){connectionCallback_=cb;}

void setMessageCallback(const MessageCallback& cb){const messageCallback_=cb;}

void setWriteCompleteCallback(const writeCompleteCallback &cb){writeCompleteCallback_=cb;}



//设置底层subloop的个数
void setThreadInitcallback(int numThreads);


//开启服务器监听
 void start();

private:

    using ConnectionMap = std::unordered_map<std::string, TcpConnectionptr>;
    EventLoop * loop_;  // 用户定义的baseLoop_，是mainloop，主要运行acceptor
    const std::string ipPort_;
    const std::string name_;
    std::unique_ptr<Acceptor> acceptor_; // 运行在mainLoop，监听新连接事件
    std::shared_ptr<EventLoopThreadPool> threadPool_;
   

ConnectionCallback connectionCallback_;//有新连接时的回调
MessageCallback messageCallback_;//有读写消息时的回调
WriteCompleteCallback writeCompleteCallback_;//消息发送成功以后的回调
ThreadInitCallback threadInitCallback_;//loop线程初始化的回调

std::atomic_int started_;
int nextConnId_;
ConnectionMap connections_;//保存所有的连接

};

