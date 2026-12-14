#include <poll.h>
#include <pthread.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <spawn.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <signal.h>
#include <vespertine/pipeline.h>
#include <vespertine/service.h>

#define CAP_VREG_CONNECT       0x2101
#define VREG_COUNT             0x4a04
#define VREG_LIST              0x4a10
#define AT_VESPERTINE_INITPKG   0x6fff0001UL

static void check(const char *what, vespertine_status_t status)
{
    if (status != VESPERTINE_OK) {
        fprintf(stderr, "%s returned native error %" PRIu32 "\n", what, status);
        exit(1);
    }
}

static void check_result(const char *what, vespertine_result_t *result)
{
    uint32_t status;
    const uint8_t *bytes;
    size_t length;

    check("result_view", vespertine_result_view(result, &status, &bytes, &length));
    if (status != 0) {
        fprintf(stderr, "%s returned remote error %" PRIu32 "\n", what, status);
        if (length != 0) {
            fwrite(bytes, 1, length, stderr);
            fputc('\n', stderr);
        }
        vespertine_result_destroy(result);
        exit(1);
    }
}

static uint64_t vreg_count(vespertine_service_t *service)
{
    vespertine_result_t *result = NULL;
    uint64_t count;

    check("VReg count", vespertine_service_call(service, VREG_COUNT, NULL, 0, &result));
    check_result("VReg count", result);
    check("result_as_u64", vespertine_result_as_u64(result, &count));
    vespertine_result_destroy(result);
    return count;
}

static size_t drain(const char *what, vespertine_stream_t *stream)
{
    size_t count = 0;

    for (;;) {
        vespertine_result_t *item = NULL;
        check(what, vespertine_stream_next(stream, &item));
        if (item == NULL)
            break;

        check_result(what, item);
        vespertine_result_destroy(item);
        ++count;
    }

    vespertine_stream_close(stream);
    return count;
}

enum { PACKET_TEST_SIZE = 96 * 1024 + 17 };

static void fail_io(const char *what)
{
    perror(what);
    exit(1);
}

static void expect_bytes(int fd, const void *expected, size_t length)
{
    const unsigned char *want = expected;
    unsigned char buffer[4093];

    while (length) {
        size_t request = length < sizeof(buffer) ? length : sizeof(buffer);
        ssize_t count = read(fd, buffer, request);
        if (count < 0 && errno == EINTR)
            continue;
        if (count < 0)
            fail_io("read");
        if (count == 0 || memcmp(buffer, want, (size_t)count) != 0) {
            fputs("packet test: short or mismatched input\n", stderr);
            exit(1);
        }
        want += count;
        length -= (size_t)count;
    }
}

static void expect_eof(int fd)
{
    unsigned char byte;
    ssize_t count;
    do {
        count = read(fd, &byte, 1);
    } while (count < 0 && errno == EINTR);
    if (count < 0)
        fail_io("read at EOF");
    if (count != 0) {
        fputs("packet test: trailing input\n", stderr);
        exit(1);
    }
}

static void write_bytes(int fd, const void *buffer, size_t length)
{
    const unsigned char *bytes = buffer;
    while (length) {
        ssize_t count = write(fd, bytes, length);
        if (count < 0 && errno == EINTR)
            continue;
        if (count < 0)
            fail_io("write");
        if (count == 0) {
            fputs("packet test: write made no progress\n", stderr);
            exit(1);
        }
        bytes += count;
        length -= (size_t)count;
    }
}

static void install_file(int fd, int target)
{
    if (fd < 0)
        fail_io("open");
    if (fd == target)
        return;
    if (dup2(fd, target) < 0)
        fail_io("dup2");
    if (close(fd) < 0)
        fail_io("close");
}

static int packet_test(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "packet-dup") == 0) {
        expect_bytes(STDIN_FILENO, "Tue", 3);
        int alias = dup(STDIN_FILENO);
        if (alias < 0)
            fail_io("dup");
        if (close(STDIN_FILENO) < 0)
            fail_io("close stdin");

        static const char tail[] = "sday\n> 42\n";
        expect_bytes(alias, tail, sizeof(tail) - 1);
        expect_eof(alias);
        puts("packet dup passed");
        return 0;
    }

    int emit = argc == 2 && strcmp(argv[1], "packet-emit") == 0;
    int check = argc == 2 && strcmp(argv[1], "packet-check") == 0;
    int save = argc == 3 && strcmp(argv[1], "packet-save") == 0;
    int load = argc == 3 && strcmp(argv[1], "packet-load") == 0;
    if (!emit && !check && !save && !load) {
        fputs("usage: ctest packet-{dup,emit,check} | packet-{save,load} PATH\n",
              stderr);
        return 2;
    }

    static unsigned char payload[PACKET_TEST_SIZE];
    for (size_t i = 0; i < sizeof(payload); ++i)
        payload[i] = (unsigned char)(i + i / 256);
    payload[1] = 0xff;
    payload[2] = 0x1b;

    if (save)
        install_file(open(argv[2], O_WRONLY | O_CREAT | O_EXCL, 0600),
                     STDOUT_FILENO);
    if (load)
        install_file(open(argv[2], O_RDONLY), STDIN_FILENO);

    if (emit || save) {
        write_bytes(STDOUT_FILENO, payload, sizeof(payload));
        if (close(STDOUT_FILENO) < 0)
            fail_io("close stdout");
    } else {
        expect_bytes(STDIN_FILENO, payload, sizeof(payload));
        expect_eof(STDIN_FILENO);
        puts("packet bytes passed");
    }
    return 0;
}

static void poll_require(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "packet-poll: %s\n", message);
        exit(1);
    }
}

static int packet_poll_test(void)
{
    int alias = dup(STDIN_FILENO);
    if (alias < 0)
        fail_io("dup");

    int flags = fcntl(alias, F_GETFL);
    if (flags < 0 || fcntl(alias, F_SETFL, flags | O_NONBLOCK) < 0)
        fail_io("fcntl");
    int shared = fcntl(STDIN_FILENO, F_GETFL);
    poll_require(shared >= 0 && (shared & O_NONBLOCK), "flag did not reach stdin");

    struct pollfd input[2] = {{STDIN_FILENO, POLLIN, 0}, {alias, POLLIN, 0}};
    poll_require(poll(input, 2, 0) == 0, "wire prefix reported as data");
    poll_require(poll(input, 2, 20) == 0, "finite poll did not time out");

    char byte;
    poll_require(read(alias, &byte, 1) == -1 && errno == EAGAIN, "expected EAGAIN");
    write_bytes(STDOUT_FILENO, "S", 1);

    poll_require(poll(input, 2, 2000) == 2, "completed packet did not wake both aliases");
    poll_require(input[0].revents == POLLIN && input[1].revents == POLLIN,
                 "unexpected events on the completed packet");
    char prefix[3];
    poll_require(read(STDIN_FILENO, prefix, sizeof(prefix)) == 3 &&
                 memcmp(prefix, "Tue", 3) == 0, "wrong first three bytes");
    poll_require(poll(input, 2, 0) == 2 &&
                 input[0].revents == POLLIN && input[1].revents == POLLIN,
                 "buffered display vanished from poll");
    write_bytes(STDOUT_FILENO, "B", 1);

    struct pollfd hangup = {alias, 0, 0};
    poll_require(poll(&hangup, 1, 2000) == 1 && hangup.revents == POLLHUP,
                 "peer closure was not reported");
    poll_require(poll(input, 2, 0) == 2 &&
                 input[0].revents == (POLLIN | POLLHUP) &&
                 input[1].revents == (POLLIN | POLLHUP),
                 "buffered data was lost on peer closure");
    expect_bytes(alias, "sday\n", 5);
    expect_eof(alias);

    if (fcntl(alias, F_SETFL, flags) < 0)
        fail_io("restore flags");
    shared = fcntl(STDIN_FILENO, F_GETFL);
    poll_require(shared >= 0 && !(shared & O_NONBLOCK), "flag did not clear through alias");
    if (close(alias) < 0)
        fail_io("close alias");
    return 0;
}

static void *drain_cursor(void *arg)
{
    int fd = *(int *)arg;
    unsigned char data[3000];
    memset(data, 'a', sizeof(data));
    expect_bytes(fd, data, sizeof(data));

    struct pollfd item = {fd, 0, 0};
    poll_require(poll(&item, 1, 0) == 1 && item.revents == POLLERR,
                 "alias did not preserve the packet error");
    return NULL;
}

static int packet_cursor_test(void)
{
    int alias = dup(STDIN_FILENO);
    if (alias < 0)
        fail_io("dup");

    struct pollfd input = {STDIN_FILENO, POLLIN, 0};
    poll_require(poll(&input, 1, 0) == 1 && input.revents == POLLIN,
                 "zero-timeout poll missed the queued 3000-byte packet");

    struct pollfd errors = {STDIN_FILENO, 0, 0};
    poll_require(poll(&errors, 1, 20) == 0, "ordinary buffered bytes satisfied an error wait");
    pthread_t worker;
    poll_require(!pthread_create(&worker, NULL, drain_cursor, &alias), "create alias reader");
    poll_require(poll(&errors, 1, 2000) == 1 && errors.revents == POLLERR,
                 "error-only waiter missed the alias transition");
    poll_require(!pthread_join(worker, NULL), "join alias reader");

    char byte;
    poll_require(read(STDIN_FILENO, &byte, 1) == -1 && errno == EIO, "read lost deferred error");
    poll_require(poll(&errors, 1, 0) == 0, "recoverable error remained set");
    write_bytes(STDOUT_FILENO, "B", 1);
    expect_eof(alias);
    if (close(alias) < 0)
        fail_io("close alias");
    return 0;
}

static void set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        fail_io("set O_NONBLOCK");
}

static int packet_first_input(int probe)
{
    set_nonblocking(STDIN_FILENO);
    if (probe) {
        struct pollfd fd = {STDIN_FILENO, POLLIN, 0};
        poll_require(poll(&fd, 1, 0) == 1 && (fd.revents & POLLIN),
                     "first poll missed a queued byte packet");
    }
    char byte;
    poll_require(read(STDIN_FILENO, &byte, 1) == 1 && byte == 'a',
                 "first nonblocking read missed a queued byte packet");
    return 0;
}

static int packet_output_test(int expected_events)
{
    int alias = dup(STDOUT_FILENO);
    if (alias < 0)
        fail_io("dup stdout");

    set_nonblocking(alias);
    int flags = fcntl(STDOUT_FILENO, F_GETFL);
    poll_require(flags >= 0 && (flags & O_NONBLOCK), "flag did not reach stdout");

    struct pollfd fd = {STDOUT_FILENO, POLLOUT, 0};
    int ready = poll(&fd, 1, 0);
    poll_require(ready == (expected_events != 0) && fd.revents == expected_events,
                 "unexpected stdout readiness");
    unsigned char data[4096];
    memset(data, 'b', sizeof(data));

    ssize_t count = write(STDOUT_FILENO, data, sizeof(data));
    if (expected_events == POLLOUT)
        poll_require(count == sizeof(data), "writable pipe missed atomic write");
    else
        poll_require(count == -1 && errno == (expected_events ? EPIPE : EAGAIN),
                     "wrong error for atomic write");
    if (close(alias) < 0)
        fail_io("close stdout alias");
    return 0;
}

static int packet_forward(int mixed)
{
    int input = dup(STDIN_FILENO);
    int output = dup(STDOUT_FILENO);
    if (input < 0 || output < 0)
        fail_io("dup packet fds");

    if (mixed) {
        struct pollfd fd = {STDIN_FILENO, POLLIN, 0};
        poll_require(poll(&fd, 1, 0) == 1 && (fd.revents & POLLIN),
                     "poll did not prepare a typed projection");
        if (dup2(output, STDIN_FILENO) < 0 || dup2(input, STDOUT_FILENO) < 0)
            fail_io("replace packet fd slots");
        set_nonblocking(input);
        vespertine_packet_t *packet;
        poll_require(vespertine_packet_read(STDIN_FILENO, &packet) == EBADF,
                     "item read used the original fd");
    }

    unsigned count = 0;
    for (;;) {
        if (mixed && count == 2) {
            char byte;
            poll_require(read(input, &byte, 1) == 1 && byte == 'x',
                         "byte read did not resume at the next packet");
            vespertine_packet_t *packet;
            poll_require(vespertine_packet_read(input, &packet) == EINVAL && !packet,
                         "item read consumed a partially projected packet");
            expect_bytes(input, "yz", 2);
            ++count;
        }

        vespertine_packet_t *packet;
        poll_require(!vespertine_packet_read(input, &packet), "item read failed");
        if (!packet)
            break;
        if (mixed) {
            vespertine_packet_view_t view;
            check("packet view", vespertine_packet_view(packet, &view));
            if (count == 1)
                poll_require(view.display && view.display_len == sizeof("Tuesday") - 1
                        && !memcmp(view.display, "Tuesday", view.display_len),
                        "item display changed after poll");
            poll_require(vespertine_packet_write(STDOUT_FILENO, packet) == EBADF,
                         "item write used the original fd");
        }
        poll_require(!vespertine_packet_write(output, packet), "item forwarding failed");
        vespertine_packet_destroy(packet);
        ++count;
    }
    if (mixed)
        poll_require(count == 3, "missing schema, value, or bytes");
    return 0;
}

/* ---- posix_spawn / waitpid / execve / pipe ---- */

#define SPAWN_SELF "/Programs/ctest.app/bin/ctest"

extern char **environ;

static int spawn_failures;

static void spawn_expect(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        ++spawn_failures;
}

/* Spawn ctest itself with a child mode, then wait for it. Returns the exit
 * code, or -1 if spawning or waiting failed. */
static int spawn_run(const posix_spawn_file_actions_t *actions, const posix_spawnattr_t *attrs,
                     const char *mode, const char *arg)
{
    char *argv[] = {"ctest", (char *)mode, (char *)arg, NULL};
    pid_t pid;
    int error = posix_spawn(&pid, SPAWN_SELF, actions, attrs, argv, environ);
    if (error) {
        printf("       posix_spawn %s: %s\n", mode, strerror(error));
        return -1;
    }
    int status;
    pid_t reaped = waitpid(pid, &status, 0);
    if (reaped != pid) {
        printf("       waitpid %s: %s\n", mode, reaped < 0 ? strerror(errno) : "wrong pid");
        return -1;
    }
    if (!WIFEXITED(status)) {
        printf("       %s did not exit normally (status %#x)\n", mode, status);
        return -1;
    }
    return WEXITSTATUS(status);
}

/* Child modes. Each exits 0 on success. */
static int spawn_child(int argc, char **argv)
{
    const char *mode = argv[1];
    int fd = argc > 2 ? atoi(argv[2]) : -1;

    if (strcmp(mode, "spawn-child-ppid") == 0)
        return getppid() == (pid_t)atol(argv[2]) ? 0 : 1;
    if (strcmp(mode, "spawn-child-ppid-exec") == 0) {
        char *next[] = {"ctest", "spawn-child-ppid", argv[2], NULL};
        execv(SPAWN_SELF, next);
        return 100;
    }
    if (strcmp(mode, "spawn-child-null") == 0) {
        /* stdin and stdout are /dev/null: not packet pipelines */
        static const char message[] = "into the void";
        char byte;
        return read(0, &byte, 1) == 0
            && write(1, message, sizeof message - 1) == (ssize_t)(sizeof message - 1) ? 0 : 1;
    }

    if (strcmp(mode, "spawn-child-stdin-null") == 0) {
        /* stdin is /dev/null; stdout stays whatever the parent had */
        char byte;
        return read(0, &byte, 1) == 0 ? 0 : 1;
    }

    if (strcmp(mode, "spawn-child-exit") == 0)
        return fd;
    if (strcmp(mode, "spawn-child-closed") == 0)
        return fcntl(fd, F_GETFD) == -1 && errno == EBADF ? 0 : 1;
    if (strcmp(mode, "spawn-child-env") == 0) {
        const char *value = getenv("CTEST_SPAWN");
        return value && strcmp(value, "yes") == 0 ? 0 : 1;
    }
    if (strcmp(mode, "spawn-child-write") == 0) {
        static const char message[] = "hello from the child";
        return write(fd, message, sizeof message - 1) == (ssize_t)(sizeof message - 1) ? 0 : 1;
    }
    if (strcmp(mode, "spawn-child-read") == 0) {
        char buffer[13];
        return read(fd, buffer, sizeof buffer) == (ssize_t)sizeof buffer
            && memcmp(buffer, "[application]", sizeof buffer) == 0 ? 0 : 1;
    }
    if (strcmp(mode, "spawn-child-drain") == 0) {
        /* blocks until every write end is closed */
        char byte;
        ssize_t count;
        while ((count = read(fd, &byte, 1)) > 0) {}
        return count == 0 ? 0 : 1;
    }
    if (strcmp(mode, "spawn-child-exec") == 0) {
        char *next[] = {"ctest", "spawn-child-exit", argv[2], NULL};
        execv(SPAWN_SELF, next);
        return 100; /* execv only returns on failure */
    }
    return 99;
}

/* $HOME/name, for the tests that need somewhere writable */
static void spawn_home_path(char *out, size_t size, const char *name)
{
    const char *home = getenv("HOME");
    snprintf(out, size, "%s/%s", home ? home : "", name);
}

static size_t spawn_slurp(const char *path, char *buffer, size_t size)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        fail_io("open for reading");
    size_t got = 0;
    ssize_t count;
    while (got < size && (count = read(fd, buffer + got, size - got)) > 0)
        got += (size_t)count;
    close(fd);
    return got;
}

static void spawn_files_test(void)
{
    char path[256];
    char buffer[128];
    posix_spawn_file_actions_t actions;

    puts("spawn: O_APPEND");
    spawn_home_path(path, sizeof path, "ctest-append.tmp");
    {
        int plain = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        int append = open(path, O_WRONLY | O_APPEND);
        if (plain < 0 || append < 0)
            fail_io("open temp file");
        write_bytes(plain, "hello", 5);
        /* without O_APPEND this would start at 0 and overwrite "hello" */
        write_bytes(append, " world", 6);
        size_t got = spawn_slurp(path, buffer, sizeof buffer);
        spawn_expect(got == 11 && memcmp(buffer, "hello world", 11) == 0, "appends land at the end");

        /* the child inherits the append description as its stdout */
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, append, 1);
        spawn_expect(spawn_run(&actions, NULL, "spawn-child-write", "1") == 0, "a file as stdout");
        posix_spawn_file_actions_destroy(&actions);
        static const char want[] = "hello worldhello from the child";
        got = spawn_slurp(path, buffer, sizeof buffer);
        spawn_expect(got == sizeof want - 1 && memcmp(buffer, want, got) == 0, "the child appended to it");

        close(plain);
        close(append);
        unlink(path);
    }

    puts("spawn: ETXTBSY");
    spawn_home_path(path, sizeof path, "ctest-exec.tmp");
    {
        /* a private copy of ourselves, so we can try writing to it while it runs */
        int source = open(SPAWN_SELF, O_RDONLY);
        int copy = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0755);
        if (source < 0 || copy < 0)
            fail_io("copy ctest");
        char chunk[4096];
        ssize_t count;
        while ((count = read(source, chunk, sizeof chunk)) > 0)
            write_bytes(copy, chunk, (size_t)count);
        close(source);
        close(copy);
        /* open() doesn't apply the mode yet */
        if (chmod(path, 0755) < 0)
            fail_io("chmod copy");

        int fds[2];
        if (pipe2(fds, O_CLOEXEC) < 0)
            fail_io("pipe2");
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, fds[0], 5);
        char *argv[] = {"ctest", "spawn-child-drain", "5", NULL};
        pid_t pid;
        int error = posix_spawn(&pid, path, &actions, NULL, argv, environ);
        posix_spawn_file_actions_destroy(&actions);
        if (error)
            printf("       posix_spawn: %s\n", strerror(error));
        spawn_expect(!error, "run the copy");

        if (!error) {
            int writer = open(path, O_WRONLY);
            spawn_expect(writer < 0 && errno == ETXTBSY, "opening it for writing fails with ETXTBSY");
            if (writer >= 0)
                close(writer);

            close(fds[1]);
            fds[1] = -1;
            int status;
            waitpid(pid, &status, 0);

            /* teardown may finish just after the exit is reported */
            for (int attempt = 0; attempt < 50; attempt++) {
                writer = open(path, O_WRONLY);
                if (writer >= 0 || errno != ETXTBSY)
                    break;
                struct timespec pause = {0, 10 * 1000 * 1000};
                nanosleep(&pause, NULL);
            }
            spawn_expect(writer >= 0, "writable again once it exits");
            if (writer >= 0)
                close(writer);
        }
        close(fds[0]);
        if (fds[1] >= 0)
            close(fds[1]);
        unlink(path);
    }
}

static int spawn_test(void)
{
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attrs;
    int fds[2];
    pid_t pid;
    int status;

    puts("spawn: exit status");
    spawn_expect(spawn_run(NULL, NULL, "spawn-child-exit", "0") == 0, "child exits 0");
    spawn_expect(spawn_run(NULL, NULL, "spawn-child-exit", "42") == 42, "child exits 42");

    puts("spawn: environment");
    {
        char *argv[] = {"ctest", "spawn-child-env", NULL};
        char *envp[] = {"CTEST_SPAWN=yes", NULL};
        int error = posix_spawn(&pid, SPAWN_SELF, NULL, NULL, argv, envp);
        spawn_expect(!error && waitpid(pid, &status, 0) == pid && WIFEXITED(status)
                     && WEXITSTATUS(status) == 0, "envp reaches the child");
    }

    puts("spawn: errors");
    {
        char *argv[] = {"ctest", NULL};
        pid = 12345;
        int error = posix_spawn(&pid, "/Programs/ctest.app/bin/missing", NULL, NULL, argv, environ);
        spawn_expect(error == ENOENT, "missing file returns ENOENT");
        spawn_expect(pid == 12345, "pid untouched on failure");
        spawn_expect(waitpid(-1, &status, WNOHANG) == -1 && errno == ECHILD, "no children: ECHILD");
    }

    puts("spawn: pipe and fd passing");
    if (pipe2(fds, O_CLOEXEC) < 0)
        fail_io("pipe2");
    posix_spawn_file_actions_init(&actions);
    /* the standard idiom: dup2 from a close-on-exec fd clears close-on-exec on the copy */
    posix_spawn_file_actions_adddup2(&actions, fds[1], 7);
    {
        char *argv[] = {"ctest", "spawn-child-write", "7", NULL};
        int error = posix_spawn(&pid, SPAWN_SELF, &actions, NULL, argv, environ);
        if (error)
            printf("       posix_spawn: %s\n", strerror(error));
        spawn_expect(!error, "spawn with dup2 onto fd 7");
        close(fds[1]);
        if (!error) {
            static const char message[] = "hello from the child";
            char buffer[64];
            size_t got = 0;
            ssize_t count;
            while ((count = read(fds[0], buffer + got, sizeof buffer - got)) > 0)
                got += (size_t)count;
            spawn_expect(count == 0, "pipe reaches EOF after the child exits");
            spawn_expect(got == sizeof message - 1 && memcmp(buffer, message, got) == 0,
                         "child's bytes arrive through the pipe");
            spawn_expect(waitpid(pid, &status, 0) == pid && WIFEXITED(status)
                         && WEXITSTATUS(status) == 0, "writer exits 0");
        }
    }
    close(fds[0]);
    posix_spawn_file_actions_destroy(&actions);

    puts("spawn: close-on-exec and addclose");
    {
        int plain = open("/Programs/ctest.app/manifest.toml", O_RDONLY);
        int cloexec = open("/Programs/ctest.app/manifest.toml", O_RDONLY | O_CLOEXEC);
        if (plain < 0 || cloexec < 0)
            fail_io("open manifest");
        char plain_arg[16], cloexec_arg[16];
        snprintf(plain_arg, sizeof plain_arg, "%d", plain);
        snprintf(cloexec_arg, sizeof cloexec_arg, "%d", cloexec);

        spawn_expect(spawn_run(NULL, NULL, "spawn-child-read", plain_arg) == 0, "inherited fd is readable");
        spawn_expect(spawn_run(NULL, NULL, "spawn-child-closed", cloexec_arg) == 0, "close-on-exec fd is not inherited");

        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addclose(&actions, plain);
        posix_spawn_file_actions_addclose(&actions, 200); /* not open: still not an error */
        spawn_expect(spawn_run(&actions, NULL, "spawn-child-closed", plain_arg) == 0, "addclose closes it");
        posix_spawn_file_actions_destroy(&actions);
        close(plain);
        close(cloexec);
    }

    puts("spawn: addopen");
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 6, "/Programs/ctest.app/manifest.toml", O_RDONLY, 0);
    spawn_expect(spawn_run(&actions, NULL, "spawn-child-read", "6") == 0, "addopen onto fd 6");
    posix_spawn_file_actions_destroy(&actions);

    puts("spawn: WNOHANG");
    if (pipe2(fds, O_CLOEXEC) < 0)
        fail_io("pipe2");
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[0], 5);
    {
        char *argv[] = {"ctest", "spawn-child-drain", "5", NULL};
        int error = posix_spawn(&pid, SPAWN_SELF, &actions, NULL, argv, environ);
        if (error)
            printf("       posix_spawn: %s\n", strerror(error));
        spawn_expect(!error, "spawn a child that blocks");
        if (!error) {
            spawn_expect(waitpid(pid, &status, WNOHANG) == 0, "WNOHANG returns 0 while it runs");
            close(fds[1]);
            fds[1] = -1;
            spawn_expect(waitpid(pid, &status, 0) == pid && WIFEXITED(status)
                         && WEXITSTATUS(status) == 0, "it exits once the write end closes");
        }
    }
    close(fds[0]);
    if (fds[1] >= 0)
        close(fds[1]);
    posix_spawn_file_actions_destroy(&actions);

    puts("spawn: posix_spawnp");
    {
        char *saved = getenv("PATH") ? strdup(getenv("PATH")) : NULL;
        setenv("PATH", "/nonexistent:/Programs/ctest.app/bin", 1);
        char *argv[] = {"ctest", "spawn-child-exit", "7", NULL};
        int error = posix_spawnp(&pid, "ctest", NULL, NULL, argv, environ);
        spawn_expect(!error && waitpid(pid, &status, 0) == pid && WIFEXITED(status)
                     && WEXITSTATUS(status) == 7, "finds ctest on PATH");
        error = posix_spawnp(&pid, "no-such-program", NULL, NULL, argv, environ);
        spawn_expect(error == ENOENT, "unknown name returns ENOENT");
        if (saved) {
            setenv("PATH", saved, 1);
            free(saved);
        } else {
            unsetenv("PATH");
        }
    }

    puts("spawn: execve");
    spawn_expect(spawn_run(NULL, NULL, "spawn-child-exec", "9") == 9, "exit status passes through execv");

    puts("spawn: documented limits");
    posix_spawnattr_init(&attrs);
    posix_spawnattr_setflags(&attrs, POSIX_SPAWN_SETPGROUP);
    {
        char *argv[] = {"ctest", "spawn-child-exit", "0", NULL};
        spawn_expect(posix_spawn(&pid, SPAWN_SELF, NULL, &attrs, argv, environ) == ENOTSUP,
                     "POSIX_SPAWN_SETPGROUP returns ENOTSUP");
    }
    posix_spawnattr_destroy(&attrs);
    puts("spawn: regular files as stdio");
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/Programs/ctest.app/manifest.toml", O_RDONLY, 0);
    spawn_expect(spawn_run(&actions, NULL, "spawn-child-read", "0") == 0, "a file as stdin");
    posix_spawn_file_actions_destroy(&actions);
    puts("spawn: getppid");
    {
        char self[16];
        snprintf(self, sizeof self, "%d", (int)getpid());
        spawn_expect(spawn_run(NULL, NULL, "spawn-child-ppid", self) == 0, "a spawned child's getppid is the spawner");
        spawn_expect(spawn_run(NULL, NULL, "spawn-child-ppid-exec", self) == 0, "getppid survives exec");
    }
    spawn_files_test();

    spawn_expect(waitpid(-1, &status, WNOHANG) == -1 && errno == ECHILD, "every child was reaped");

    if (spawn_failures)
        printf("spawn: %d FAILED\n", spawn_failures);
    else
        puts("spawn: all passed");
    return spawn_failures ? 1 : 0;
}

/* ---- vfork ---- */

/* Waits for a vfork child. Returns its wait status, or -1. */
static int vfork_wait(pid_t pid)
{
    int status;
    pid_t reaped = waitpid(pid, &status, 0);
    if (reaped != pid) {
        printf("       waitpid: %s\n", reaped < 0 ? strerror(errno) : "wrong pid");
        return -1;
    }
    return status;
}

static int exited_with(int status, int code)
{
    return status != -1 && WIFEXITED(status) && WEXITSTATUS(status) == code;
}

/* Anything the child writes and the parent reads must be volatile, as with any vfork. */
static int vfork_test(void)
{
    pid_t pid;
    int status;

    puts("vfork: _exit");
    pid = vfork();
    if (pid == 0)
        _exit(3);
    spawn_expect(pid > 0, "the parent gets a pid");
    spawn_expect(exited_with(vfork_wait(pid), 3), "waitpid reports the child's _exit status");

    puts("vfork: shared memory");
    {
        volatile int seen = 0;
        pid = vfork();
        if (pid == 0) {
            seen = 1;
            _exit(0);
        }
        spawn_expect(seen == 1, "the parent sees the child's writes");
        vfork_wait(pid);
    }

    puts("vfork: execve");
    pid = vfork();
    if (pid == 0) {
        char *argv[] = {"ctest", "spawn-child-exit", "9", NULL};
        execv(SPAWN_SELF, argv);
        _exit(100);
    }
    spawn_expect(exited_with(vfork_wait(pid), 9), "waitpid reports the exec'd program's status");

    pid = vfork();
    if (pid == 0) {
        char *argv[] = {"ctest", NULL};
        execv("/Programs/ctest.app/bin/missing", argv);
        _exit(errno == ENOENT ? 127 : 1);
    }
    spawn_expect(exited_with(vfork_wait(pid), 127), "a failed exec returns to the child with ENOENT");

    puts("vfork: fds");
    {
        int plain = open("/Programs/ctest.app/manifest.toml", O_RDONLY);
        if (plain < 0)
            fail_io("open manifest");
        volatile int opened = -1;
        pid = vfork();
        if (pid == 0) {
            /* rearrange fds the way a shell does before an exec */
            opened = open("/Programs/ctest.app/manifest.toml", O_RDONLY);
            if (opened < 0 || dup2(plain, 8) < 0 || close(plain) < 0)
                _exit(101);
            char *argv[] = {"ctest", "spawn-child-read", "8", NULL};
            execv(SPAWN_SELF, argv);
            _exit(100);
        }
        spawn_expect(exited_with(vfork_wait(pid), 0), "the program reads the fd the child set up");
        spawn_expect(fcntl(8, F_GETFD) == -1 && errno == EBADF, "the child's dup2 didn't reach the parent");
        spawn_expect(opened >= 0 && fcntl(opened, F_GETFD) == -1 && errno == EBADF,
                     "an fd only the child opened is closed");

        /* the program shared plain's cursor, so rewind before reading */
        char buffer[13];
        spawn_expect(lseek(plain, 0, SEEK_SET) == 0 && read(plain, buffer, sizeof buffer) == (ssize_t)sizeof buffer
                     && memcmp(buffer, "[application]", sizeof buffer) == 0,
                     "the child's close didn't close the parent's fd");
        close(plain);
    }

    puts("vfork: pipe");
    {
        int fds[2];
        if (pipe2(fds, O_CLOEXEC) < 0)
            fail_io("pipe2");
        pid = vfork();
        if (pid == 0) {
            if (dup2(fds[1], 7) < 0)
                _exit(101);
            char *argv[] = {"ctest", "spawn-child-write", "7", NULL};
            execv(SPAWN_SELF, argv);
            _exit(100);
        }
        close(fds[1]);

        /* EOF only comes if the child's own copy of the write end was dropped */
        static const char message[] = "hello from the child";
        char buffer[64];
        size_t got = 0;
        ssize_t count;
        while ((count = read(fds[0], buffer + got, sizeof buffer - got)) > 0)
            got += (size_t)count;
        spawn_expect(count == 0, "the pipe reaches EOF");
        spawn_expect(got == sizeof message - 1 && memcmp(buffer, message, got) == 0, "the program's bytes arrive");
        spawn_expect(exited_with(vfork_wait(pid), 0), "the writer exits 0");
        close(fds[0]);
    }

    puts("vfork: cwd");
    {
        char before[256], after[256];
        if (!getcwd(before, sizeof before))
            fail_io("getcwd");
        pid = vfork();
        if (pid == 0)
            _exit(chdir("/Programs/ctest.app") == 0 ? 0 : 1);
        spawn_expect(exited_with(vfork_wait(pid), 0), "the child can chdir");
        spawn_expect(getcwd(after, sizeof after) && strcmp(before, after) == 0,
                     "the parent's cwd is unchanged and still usable");
    }

    puts("vfork: signals");
    {
        pid = vfork();
        if (pid == 0) {
            signal(SIGINT, SIG_IGN);
            _exit(0);
        }
        vfork_wait(pid);
        struct sigaction current;
        spawn_expect(sigaction(SIGINT, NULL, &current) == 0 && current.sa_handler == SIG_DFL,
                     "the child's sigaction didn't reach the parent");

        pid = vfork();
        if (pid == 0) {
            raise(SIGTERM);
            _exit(100);
        }
        status = vfork_wait(pid);
        spawn_expect(status != -1 && WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM,
                     "a signal's default action ends only the child");
    }

    puts("vfork: getppid");
    {
        char self[16];
        snprintf(self, sizeof self, "%d", (int)getpid());
        volatile pid_t seen = 0;
        pid = vfork();
        if (pid == 0) {
            seen = getppid();
            _exit(0);
        }
        vfork_wait(pid);
        spawn_expect(seen == getpid(), "a vfork child's getppid is the vforking process");

        pid = vfork();
        if (pid == 0) {
            char *argv[] = {"ctest", "spawn-child-ppid", self, NULL};
            execv(SPAWN_SELF, argv);
            _exit(100);
        }
        spawn_expect(exited_with(vfork_wait(pid), 0), "a program exec'd from a vfork child has us as its parent");
    }

    puts("vfork: nested");
    {
        /* hush's heredoc writer: vfork, vfork again, exec in the grandchild, _exit in the middle */
        int plain = open("/Programs/ctest.app/manifest.toml", O_RDONLY);
        if (plain < 0)
            fail_io("open manifest");
        volatile pid_t inner = -1;
        volatile int inner_errno = 0;
        pid = vfork();
        if (pid == 0) {
            if (dup2(plain, 9) < 0)
                _exit(101);
            inner = vfork();
            if (inner == 0) {
                /* the grandchild changes the middle child's table before it execs */
                if (close(9) < 0 || dup2(plain, 8) < 0)
                    _exit(102);
                char *argv[] = {"ctest", "spawn-child-read", "8", NULL};
                execv(SPAWN_SELF, argv);
                _exit(100);
            }
            if (inner < 0) {
                inner_errno = errno;
                _exit(103);
            }
            /* back in the middle child, with its own table: 9 open, 8 never was */
            _exit(fcntl(9, F_GETFD) != -1 && fcntl(8, F_GETFD) == -1 ? 0 : 104);
        }
        if (inner_errno)
            printf("       inner vfork: %s\n", strerror(inner_errno));
        spawn_expect(exited_with(vfork_wait(pid), 0), "the middle child's fds survive its own vfork child");
        spawn_expect(inner > 0 && exited_with(vfork_wait(inner), 0), "the grandchild runs, and we wait for it");
        spawn_expect(fcntl(9, F_GETFD) == -1 && errno == EBADF, "neither child's fd changes reached the parent");
        close(plain);
    }

    spawn_expect(waitpid(-1, &status, WNOHANG) == -1 && errno == ECHILD, "every child was reaped");

    if (spawn_failures)
        printf("vfork: %d FAILED\n", spawn_failures);
    else
        puts("vfork: all passed");
    return spawn_failures ? 1 : 0;
}

/* ---- execve in place ---- */

static void exec_on_usr1(int sig) { (void)sig; }

static void *exec_blocked_reader(void *arg)
{
    char byte;
    read((int)(intptr_t)arg, &byte, 1); /* never written: exec must kill us here */
    return NULL;
}

static int exec_signal_is(int sig, void (*handler)(int))
{
    struct sigaction sa;
    return sigaction(sig, NULL, &sa) == 0 && sa.sa_handler == handler;
}

static int exec_signal_blocked(int sig)
{
    sigset_t set;
    return sigprocmask(SIG_BLOCK, NULL, &set) == 0 && sigismember(&set, sig) == 1;
}

/* Child modes for exec_test. Each exits 0 on success; exec-check's codes say which check failed. */
static int exec_child(int argc, char **argv)
{
    const char *mode = argv[1];

    if (strcmp(mode, "exec-stage") == 0) {
        /* signal state: SIGINT ignored, SIGUSR1 handled, SIGTERM blocked, SIGUSR2 blocked and pending */
        sigset_t block;
        sigemptyset(&block);
        sigaddset(&block, SIGTERM);
        sigaddset(&block, SIGUSR2);
        if (signal(SIGINT, SIG_IGN) == SIG_ERR || signal(SIGUSR1, exec_on_usr1) == SIG_ERR
            || sigprocmask(SIG_BLOCK, &block, NULL) || raise(SIGUSR2))
            return 101;

        int keep = open(SPAWN_SELF, O_RDONLY);
        int gone = open(SPAWN_SELF, O_RDONLY | O_CLOEXEC);
        if (keep < 0 || gone < 0)
            return 102;

        /* a live child and a vfork child that ended before it became a process */
        char *grandchild_argv[] = {"ctest", "spawn-child-exit", "7", NULL};
        pid_t live;
        if (posix_spawn(&live, SPAWN_SELF, NULL, NULL, grandchild_argv, environ))
            return 103;
        pid_t finished = vfork();
        if (finished == 0)
            _exit(5);
        if (finished < 0)
            return 104;

        /* another thread, blocked in a read, which the exec has to kill */
        int never[2];
        pthread_t reader;
        if (pipe(never) || pthread_create(&reader, NULL, exec_blocked_reader, (void *)(intptr_t)never[0]))
            return 105;

        char pid_arg[16], keep_arg[16], gone_arg[16], live_arg[16], finished_arg[16];
        snprintf(pid_arg, sizeof pid_arg, "%d", (int)getpid());
        snprintf(keep_arg, sizeof keep_arg, "%d", keep);
        snprintf(gone_arg, sizeof gone_arg, "%d", gone);
        snprintf(live_arg, sizeof live_arg, "%d", (int)live);
        snprintf(finished_arg, sizeof finished_arg, "%d", (int)finished);
        char *next[] = {"ctest", "exec-check", pid_arg, keep_arg, gone_arg, live_arg, finished_arg, NULL};
        execv(SPAWN_SELF, next);
        return 100;
    }

    if (strcmp(mode, "exec-check") == 0) {
        if (argc != 7)
            return 99;
        int status;
        char magic[4];

        if (getpid() != atoi(argv[2]))
            return 1; /* not the same process */
        int keep = atoi(argv[3]);
        if (lseek(keep, 0, SEEK_SET) != 0 || read(keep, magic, sizeof magic) != (ssize_t)sizeof magic
            || memcmp(magic, "\x7f" "ELF", 4))
            return 2; /* inherited fd lost */
        if (fcntl(atoi(argv[4]), F_GETFD) != -1 || errno != EBADF)
            return 3; /* close-on-exec fd survived */
        if (!exec_signal_is(SIGINT, SIG_IGN))
            return 4; /* ignored signal not kept */
        if (!exec_signal_is(SIGUSR1, SIG_DFL))
            return 5; /* handler not reset */
        if (!exec_signal_blocked(SIGTERM))
            return 6; /* mask not kept */
        sigset_t pending;
        if (sigpending(&pending) || sigismember(&pending, SIGUSR2) != 1)
            return 7; /* pending signal lost */
        if (waitpid(atoi(argv[5]), &status, 0) != atoi(argv[5]) || !WIFEXITED(status) || WEXITSTATUS(status) != 7)
            return 8; /* live child lost */
        if (waitpid(atoi(argv[6]), &status, 0) != atoi(argv[6]) || !WIFEXITED(status) || WEXITSTATUS(status) != 5)
            return 9; /* finished vfork child lost */
        if (waitpid(-1, &status, WNOHANG) != -1 || errno != ECHILD)
            return 10; /* a child we didn't have */
        return 0;
    }

    if (strcmp(mode, "exec-ignore") == 0) {
        signal(SIGINT, SIG_IGN);
        char *next[] = {"ctest", "exec-ignored", NULL};
        execv(SPAWN_SELF, next);
        return 100;
    }

    if (strcmp(mode, "exec-ignored") == 0) {
        /* fd 8: tell the parent we're the new image; fd 9: wait until it has sent SIGINT */
        char byte = 'r';
        if (write(8, &byte, 1) != 1 || read(9, &byte, 1) != 1)
            return 1;
        return 0;
    }

    if (strcmp(mode, "exec-spawned-inherit") == 0)
        return exec_signal_is(SIGINT, SIG_IGN) && exec_signal_blocked(SIGUSR2) ? 0 : 1;
    if (strcmp(mode, "exec-spawned-reset") == 0)
        return exec_signal_is(SIGINT, SIG_DFL) && !exec_signal_blocked(SIGUSR2) ? 0 : 1;

    return 99;
}

static int exec_test(void)
{
    puts("exec: a failed exec returns");
    {
        int fd = open(SPAWN_SELF, O_RDONLY);
        char *argv[] = {"missing", NULL};
        errno = 0;
        spawn_expect(execv("/Programs/ctest.app/bin/missing", argv) == -1 && errno == ENOENT, "missing file returns ENOENT");
        char magic[4];
        spawn_expect(fd >= 0 && read(fd, magic, sizeof magic) == (ssize_t)sizeof magic, "fds survive a failed exec");
        close(fd);
    }

    puts("exec: replaces the image in place");
    {
        int code = spawn_run(NULL, NULL, "exec-stage", NULL);
        if (code != 0)
            printf("       exec-stage/exec-check exited %d\n", code);
        spawn_expect(code == 0, "pid, fds, signal state and children carried across exec");
    }

    puts("exec: an ignored SIGINT stays ignored");
    {
        int ready[2], go[2];
        if (pipe2(ready, O_CLOEXEC) || pipe2(go, O_CLOEXEC))
            fail_io("pipe2");
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, ready[1], 8);
        posix_spawn_file_actions_adddup2(&actions, go[0], 9);
        char *argv[] = {"ctest", "exec-ignore", NULL};
        pid_t pid;
        int error = posix_spawn(&pid, SPAWN_SELF, &actions, NULL, argv, environ);
        posix_spawn_file_actions_destroy(&actions);
        close(ready[1]);
        close(go[0]);

        char byte = 0;
        int status = -1;
        if (!error && read(ready[0], &byte, 1) == 1) {
            kill(pid, SIGINT);
            struct timespec pause = {0, 50 * 1000 * 1000};
            nanosleep(&pause, NULL); /* let the kernel deliver it before we release the child */
            byte = 'g';
            write(go[1], &byte, 1);
            if (waitpid(pid, &status, 0) != pid)
                status = -1;
        }
        close(ready[0]);
        close(go[1]);
        spawn_expect(!error && exited_with(status, 0), "child survives SIGINT after exec");
    }

    puts("exec: posix_spawn signal inheritance");
    {
        sigset_t usr2, empty;
        sigemptyset(&usr2);
        sigaddset(&usr2, SIGUSR2);
        sigemptyset(&empty);
        signal(SIGINT, SIG_IGN);
        sigprocmask(SIG_BLOCK, &usr2, NULL);

        spawn_expect(spawn_run(NULL, NULL, "exec-spawned-inherit", NULL) == 0, "ignored signals and mask inherited");

        posix_spawnattr_t attrs;
        posix_spawnattr_init(&attrs);
        sigset_t intr;
        sigemptyset(&intr);
        sigaddset(&intr, SIGINT);
        posix_spawnattr_setsigdefault(&attrs, &intr);
        posix_spawnattr_setsigmask(&attrs, &empty);
        posix_spawnattr_setflags(&attrs, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
        spawn_expect(spawn_run(NULL, &attrs, "exec-spawned-reset", NULL) == 0, "SETSIGDEF and SETSIGMASK applied");
        posix_spawnattr_destroy(&attrs);

        sigprocmask(SIG_UNBLOCK, &usr2, NULL);
        signal(SIGINT, SIG_DFL);
    }

    if (spawn_failures)
        printf("exec: %d FAILED\n", spawn_failures);
    else
        puts("exec: all passed");
    return spawn_failures ? 1 : 0;
}

/* ---- /dev/null (needs the Null device bound at /dev/null) ---- */

static int null_test(void)
{
    char byte;
    int fd;
    pid_t pid;
    struct stat st;

    puts("null: the device");
    spawn_expect(stat("/dev/null", &st) == 0 && S_ISCHR(st.st_mode), "stat reports a character device");
    fd = open("/dev/null", O_RDWR);
    spawn_expect(fd >= 0 && read(fd, &byte, 1) == 0, "reading gives end of file");
    spawn_expect(fd >= 0 && write(fd, "discard", 7) == 7, "writing accepts everything");
    spawn_expect(fd >= 0 && lseek(fd, 0, SEEK_END) == 0, "seeking stays at 0");
    close(fd);
    fd = open("/dev/null", O_WRONLY | O_TRUNC | O_APPEND);
    spawn_expect(fd >= 0 && write(fd, "x", 1) == 1, "O_TRUNC and O_APPEND opens work, for > and >>");
    close(fd);

    puts("null: as a child's stdio");
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
    spawn_expect(spawn_run(&actions, NULL, "spawn-child-null", NULL) == 0, "through posix_spawn file actions");
    posix_spawn_file_actions_destroy(&actions);

    pid = vfork();
    if (pid == 0) {
        /* the way a shell gives a background job /dev/null as stdin */
        close(0);
        if (open("/dev/null", O_RDONLY) != 0)
            _exit(101);
        char *argv[] = {"ctest", "spawn-child-stdin-null", NULL};
        execv(SPAWN_SELF, argv);
        _exit(100);
    }
    spawn_expect(exited_with(vfork_wait(pid), 0), "close(0) then open() takes fd 0, through a vfork child");
    spawn_expect(fcntl(0, F_GETFD) != -1, "the vfork child's close(0) left our stdin alone");

    if (spawn_failures)
        printf("null: %d FAILED\n", spawn_failures);
    else
        puts("null: all passed");
    return spawn_failures ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "null") == 0)
        return null_test();
    if (argc >= 2 && strncmp(argv[1], "exec-", 5) == 0)
        return exec_child(argc, argv);
    if (argc == 2 && strcmp(argv[1], "exec") == 0)
        return exec_test();
    if (argc >= 2 && strncmp(argv[1], "spawn-child-", 12) == 0)
        return spawn_child(argc, argv);
    if (argc == 2 && strcmp(argv[1], "spawn") == 0)
        return spawn_test();
    if (argc == 2 && strcmp(argv[1], "vfork") == 0)
        return vfork_test();
    if (argc == 2 && strcmp(argv[1], "packet-first-read") == 0)
        return packet_first_input(0);
    if (argc == 2 && strcmp(argv[1], "packet-first-poll") == 0)
        return packet_first_input(1);
    if (argc == 2 && strcmp(argv[1], "packet-output-full") == 0)
        return packet_output_test(0);
    if (argc == 2 && strcmp(argv[1], "packet-output-ready") == 0)
        return packet_output_test(POLLOUT);
    if (argc == 2 && strcmp(argv[1], "packet-output-closed") == 0)
        return packet_output_test(POLLERR);
    if (argc == 2 && strcmp(argv[1], "packet-forward") == 0)
        return packet_forward(0);
    if (argc == 2 && strcmp(argv[1], "packet-mixed") == 0)
        return packet_forward(1);
    if (argc == 2 && strcmp(argv[1], "packet-cursor") == 0)
        return packet_cursor_test();
    if (argc == 2 && strcmp(argv[1], "packet-poll") == 0)
        return packet_poll_test();
    if (argc > 1) return packet_test(argc, argv);
    vespertine_service_t *service = NULL;
    vespertine_stream_t *stream = NULL;

    check("open VReg", vespertine_service_open(
        "/Services/VRegistry", CAP_VREG_CONNECT, &service));

    printf("VReg count = %" PRIu64 "\n", vreg_count(service));

    check("start VReg list", vespertine_service_call_stream(
        service, VREG_LIST, NULL, 0, &stream));
    printf("VReg list = %zu items\n", drain("VReg list", stream));

    printf("VReg count after list = %" PRIu64 "\n", vreg_count(service));
    vespertine_service_close(service);

    /* The root handle is the first field of ProcessInitPackage. */
    uintptr_t package = (uintptr_t)getauxval(AT_VESPERTINE_INITPKG);
    if (package == 0) {
        fputs("missing Vespertine init package\n", stderr);
        return 1;
    }

    uintptr_t root;
    memcpy(&root, (const void *)package, sizeof(root));
    check("start root list", vespertine_directory_list(root, 0, &stream));
    printf("Root list = %zu entries\n", drain("root list", stream));

    return 0;
}
