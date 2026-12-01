#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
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

int main(void)
{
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
