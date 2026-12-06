#define _DEFAULT_SOURCE

#include "el_linux_input.h"
#include "el_debug.h"
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#define SHARE_MAX 64
#define PROGRAM_NAME "elainable-bms-input"
#define WAIT_MS 200

union share_control {
    char            buf[CMSG_SPACE(sizeof(int) * SHARE_MAX)];
    struct cmsghdr  align;
};

int el_linux_input_fds_send(const char *path, el_sys_input_fds *fds)
{
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    union share_control control;
    size_t n = fds->len < SHARE_MAX ? fds->len : SHARE_MAX;
    char count = (char)n;
    struct iovec iov = { .iov_base = &count, .iov_len = 1 };
    struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1 };
    int sock = socket(AF_UNIX, SOCK_STREAM, 0);

    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);

    if (sock < 0 || connect(sock, (struct sockaddr *)&addr, sizeof(addr)))
    {
        debug_error("input share: connect %s failed", path);

        if (sock >= 0)
        {
            close(sock);
        }

        return 1;
    }

    if (n)
    {
        memset(&control, 0, sizeof(control));
        msg.msg_control = control.buf;
        msg.msg_controllen = CMSG_SPACE(sizeof(int) * n);

        struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);

        cmsg->cmsg_level = SOL_SOCKET;
        cmsg->cmsg_type = SCM_RIGHTS;
        cmsg->cmsg_len = CMSG_LEN(sizeof(int) * n);
        memcpy(CMSG_DATA(cmsg), fds->ptr, sizeof(int) * n);
    }

    int sent = sendmsg(sock, &msg, 0) == 1;

    close(sock);

    return !sent;
}

static int fds_receive(int sock, el_sys_input_fds *out)
{
    union share_control control;
    char count;
    struct iovec iov = { .iov_base = &count, .iov_len = 1 };
    struct msghdr msg = {
        .msg_iov = &iov,
        .msg_iovlen = 1,
        .msg_control = control.buf,
        .msg_controllen = sizeof(control.buf),
    };
    int client = accept(sock, NULL, NULL);

    if (client < 0)
    {
        return 1;
    }

    ssize_t got = recvmsg(client, &msg, 0);

    close(client);

    if (got != 1)
    {
        return 1;
    }

    for (struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg); cmsg; cmsg = CMSG_NXTHDR(&msg, cmsg))
    {
        if (cmsg->cmsg_level != SOL_SOCKET || cmsg->cmsg_type != SCM_RIGHTS)
        {
            continue;
        }

        size_t n = (cmsg->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        int fds[SHARE_MAX];

        memcpy(fds, CMSG_DATA(cmsg), sizeof(int) * (n < SHARE_MAX ? n : SHARE_MAX));

        for (size_t i = 0; i < n && i < SHARE_MAX; i++)
        {
            el_lib_vec_push(out, fds[i]);
        }
    }

    return 0;
}

static void program_path(char *out, size_t size)
{
    char exe[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    char *slash;

    if (n <= 0)
    {
        snprintf(out, size, "./%s", PROGRAM_NAME);
        return;
    }

    exe[n] = '\0';
    slash = strrchr(exe, '/');

    if (slash)
    {
        *slash = '\0';
    }

    snprintf(out, size, "%s/%s", exe, PROGRAM_NAME);
}

static int program_wait(int sock, pid_t pid, el_sys_input_fds *out)
{
    struct pollfd p = { .fd = sock, .events = POLLIN };
    int exited = 0;

    for (;;)
    {
        if (poll(&p, 1, WAIT_MS) > 0)
        {
            return fds_receive(sock, out);
        }

        if (exited)
        {
            return 1;
        }

        exited = waitpid(pid, NULL, WNOHANG) == pid;
    }
}

int el_linux_input_keyboard_request(el_sys_input_fds *out)
{
    char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
    char program[PATH_MAX + sizeof(PROGRAM_NAME) + 1];
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    const char *runtime = getenv("XDG_RUNTIME_DIR");

    el_linux_input_keyboard_get(out);

    if (out->len)
    {
        return 0;
    }

    snprintf(path, sizeof(path), "%s/elainable-bms-input-%d.sock", runtime && runtime[0] ? runtime : "/tmp", (int)getpid());
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);
    unlink(path);

    int sock = socket(AF_UNIX, SOCK_STREAM, 0);

    if (sock < 0 || bind(sock, (struct sockaddr *)&addr, sizeof(addr)) || listen(sock, 1))
    {
        debug_error("input share: socket %s failed", path);

        if (sock >= 0)
        {
            close(sock);
        }

        return 1;
    }

    program_path(program, sizeof(program));
    debug_info("input share: asking %s for keyboards", program);
    fflush(stdout);

    pid_t pid = fork();

    if (pid == 0)
    {
        close(sock);
        execlp("sudo", "sudo", program, path, (char *)NULL);
        _exit(127);
    }

    int failed = pid < 0 || program_wait(sock, pid, out);

    if (pid > 0)
    {
        waitpid(pid, NULL, 0);
    }

    close(sock);
    unlink(path);

    debug_info("input share: %zu keyboards received", out->len);

    return failed || !out->len;
}
