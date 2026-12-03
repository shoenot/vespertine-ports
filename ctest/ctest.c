#include <poll.h>
#include <pthread.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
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
    poll_require(poll(&input, 1, 0) == 0, "zero timeout exceeded one probe budget");
    poll_require(poll(&input, 1, 2000) == 1 && input.revents == POLLIN,
                 "budgeted decoder lost the packet");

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

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "packet-cursor") == 0)
        return packet_cursor_test();
    if (argc == 2 && strcmp(argv[1], "packet-poll") == 0)
        return packet_poll_test();
    if (argc > 1) return packet_test(argc, argv);
    vespertine_service_t *service = NULL;
    vespertine_stream_t *stream = NULL;

    check("open VReg", vespertine_service_open(
        "/System/Services/VRegistry", CAP_VREG_CONNECT, &service));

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
