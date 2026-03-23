#include "noncopyable.h"
#include "Callbacks.h"
#include <memory>
#include <string>
#include <atomic>
#include "InetAddress.h"
#include "Buffer.h"
#include "Timestamp.h"
#include <string>
//前向声明
class Channel;
class EventLoop;
class Socket;

//用户将回调给TcpServer，然后由TcpServer的回调给TcpConnection，然后设置给channel，channel注册给Poller。
/**
*TcpConnection => Acceptor =>有一个新用户连接，通过accept函数拿到connfd
*=> TcpConnection设置回调 =>Channel =>Poller => Channel的回调操作
*/
class TcpConnection : noncopyable, public: std::enable_shared_from_this <TcpConnection>
{
public:
TcpConnection( EventLoop *Loop,
                const std::string &name,
                int sockfd,
                const InetAddress& localAddr,
                const InetAddress& peerAddr);
~TcpConnection();
EventLoop* getLoop() const{ return loop_;}
const std::string& name() const {return name_;}
const InetAddress& localAddress() const {return localAddr_;}
const InetAddress& peerAddress() const {return peerAddr_;}

bool connected() const {return state_ = = kConnected;}
//发送数据
void send(const void *message, int len);
//关闭连接
void shutdown();

void setConnectionCallback(const ConnectionCallback& cb)
{
    connectionCallback_ = cb;
}

void setMessageCallback(const MessageCallback& cb)
{
    messageCallback_ = cb;
}

void setWriteCompleteCallback(const WriteCompleteCallback& cb)
{
    writeCompleteCallback_ = cb;
}

void setHighWaterMarkCallback(const HighWaterMarkCallback& cb, size_t highWaterMark)
{
    highWaterMarkCallback_ = cb;
    highWaterMark_ = highWaterMark;
}

void setCloseCallback(const CloseCallback& cb)
{
closeCallback_ = cb;
}

//连接建立
void connectEstablished();
//连接销毁
void connectionDestroyed();

void setState(StateE state){ state_=state;}
private:
enum StateE {kDisconnected, kConnecting, kConnected, kDisconnecting};
void handleRead(Timestamp receiveTime);
void handleWrite( );
void handleClose( );
void handleError( );

void send(const std::string &buf);
void sendInLoop(const void* message, size_t len);

void shutdown();
void shutdownInLoop( );

EventLoop *loop_;//TcpConnection往下分发给subReactor，所以这里是subloop
const std::string name_;
std::atomic_int state_;
bool reading_;

//这里使用和Acceptor类似，Acceptor=>mainLoop     TcpConnection=>subLoop
std::unique_ptr<Socket>  socket_;
std::unique_ptr<Channel>  channel_;

const InetAddress  localAddr_;
const InetAddress  peerAddr_;

//回调
ConnectionCallback  connectionCallback_;//有新连接时的回调
MessageCallback  messageCallback_;//有读写消息的回调
WriteCompleteCallback  writeCompleteCallback_;//消息发送成功以后的回调
HighWaterMarkCallback  highWaterMarkCallback_;
CloseCallback  closeCallback_;
size_t  highWaterMark_;

//缓冲区
Buffer  inputBuffer_; //接收数据的缓冲区
Buffer  outputBuffer_; //发送数据的缓冲区
};