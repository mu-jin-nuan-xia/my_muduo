#include "Buffer.h"
#include <errno.h>
#include <sys/uio.h>
#include <unistd.h>
/*从fd上读取数据  Poller工作在LT模式
Buffer缓冲区是有大小的，但是从fd上读数据的时候，却不知道tcp数据最终的大小
从文件描述符 fd 中读取数据，一次性读到尽量多，先放 Buffer 里，放不下就临时放栈上大缓冲区，再合并进 Buffer。
*/
ssize_t Buffer::readFd(int fd, int* saveErrno)
{//作用：Buffer 满了之后，多出来的数据先放这里
char extrabuf[65536] = {0};//栈上的内存空间，用作
struct iovec vec[2];
/*使用readv分散读，readv 可以一次往两块内存写数据，这就是散布读。
我们准备两块内存：
- 第一块：Buffer 自己的可写区
- 第二块：栈上 extrabuf（备用）*/
//第一块缓冲区
const size_t writable = writableBytes();//这是Buffer底层缓冲区剩余的可写空间大小
vec[0].iov_base = begin()+writerIndex_;
vec[0].iov_len = writable;

//Buffer满了，就往这里写。
vec[1].iov_base = extrabuf;
vec[1].iov_len = sizeof extrabuf;
//决定用几块缓冲区
//- Buffer 空间小 → 用两块（Buffer + extrabuf）
//- Buffer 空间够大 → 只用一块
const int iovcnt = (writable<sizeof extrabuf)?2:1;
const ssize_t n =::readv(fd, &vec, iovcnt);
if(n<0)
{
*saveErrno = errno;//出现错误，保存错误码
}
else if(n<=writable)//数据全部放进 Buffer 了
{
writerIndex_+=n;
}
else//数据太多，Buffer 放不下，用到了 extrabuf
{
writerIndex_ =buffer_.size();
append(extrabuf, n - writable);
}
return n;
}
ssize_t Buffer::writeFd(int fd, int* saveErrno)
{
ssize_t n = ::write(fd, peek(), readableBytes());
if(n<0)
{
*saveErrno = errno;
}
return n;
}