// Optional Linux benchmark controller. Only the initial file
// authentication and immutable precomputation live in the parent.
// Each fresh process gets the controller's two ordinary batch pipes.
#ifdef __linux__
#include <cerrno>
#include <csignal>
#include <cstring>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
bool fork_batch(int control) {
    int kind=0;
    socklen_t length=sizeof(kind);
    if (control<3 || getsockopt(control,SOL_SOCKET,SO_TYPE,&kind,&length) ||
        kind!=SOCK_SEQPACKET) throw std::invalid_argument("expected local batch control socket");
    sockaddr_storage peer{};
    length=sizeof(peer);
    if (getpeername(control,reinterpret_cast<sockaddr*>(&peer),&length) ||
        peer.ss_family!=AF_UNIX) throw std::invalid_argument("expected local batch peer");
    if (send(control,"ready",5,MSG_NOSIGNAL)!=5) return false;
    auto parent=getpid();
    while (true) {
        char command=0;
        struct iovec part{&command,1};
        int pipes[2]{};
        alignas(struct cmsghdr) char data[CMSG_SPACE(sizeof(pipes))]{};
        struct msghdr bundle{};
        bundle.msg_iov=&part;
        bundle.msg_iovlen=1;
        bundle.msg_control=data;
        bundle.msg_controllen=sizeof(data);
        ssize_t got;
        do { got=recvmsg(control,&bundle,MSG_CMSG_CLOEXEC); } while (got<0 && errno==EINTR);
        if (!got) return false;
        auto* c=CMSG_FIRSTHDR(&bundle);
        if (got!=1 || command!='+' || (bundle.msg_flags&(MSG_TRUNC|MSG_CTRUNC)) ||
            !c || c->cmsg_level!=SOL_SOCKET || c->cmsg_type!=SCM_RIGHTS ||
            c->cmsg_len!=CMSG_LEN(sizeof(pipes)) || CMSG_NXTHDR(&bundle,c))
            throw std::runtime_error("invalid batch pipe request");
        std::memcpy(pipes,CMSG_DATA(c),sizeof(pipes));
        if (pipes[0]<3 || pipes[1]<3)
            throw std::runtime_error("invalid pipe descriptor");
        pid_t pid=fork();
        if (pid<0) throw std::runtime_error("worker creation failed");
        if (!pid) {
            if (prctl(PR_SET_PDEATHSIG,SIGKILL)!=0 || getppid()!=parent || setsid()<0 ||
                dup2(pipes[0],STDIN_FILENO)<0 || dup2(pipes[1],STDOUT_FILENO)<0) _exit(111);
            close(pipes[0]);
            close(pipes[1]);
            auto tag="pid "+std::to_string(getpid());
            if (send(control,tag.data(),tag.size(),MSG_NOSIGNAL)!=ssize_t(tag.size())) _exit(112);
            close(control);
            return true;
        }
        close(pipes[0]);
        close(pipes[1]);
        int status;
        pid_t done;
        do { done=waitpid(pid,&status,0); } while (done==-1 && errno==EINTR);
        if (done!=pid) throw std::runtime_error("worker wait failed");
        int code=WIFEXITED(status)?WEXITSTATUS(status):-WTERMSIG(status);
        auto tag="exit "+std::to_string(code);
        if (send(control,tag.data(),tag.size(),MSG_NOSIGNAL)!=ssize_t(tag.size())) return false;
    }
}
} // namespace
#else
namespace {
bool fork_batch(int) {
    throw std::invalid_argument("fork batch needs Linux");
}
} // namespace
#endif
