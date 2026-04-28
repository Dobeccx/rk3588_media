#include "capture.h"

#include <stdlib.h>

int main(int argc, char **argv)
{
    char device[64] = "/dev/video0";
    struct capture_context ctx;

    if (argc > 1) {
        build_device_path(argv[1], device, sizeof(device));
    }
    if (argc > 4) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    init_capture_context(&ctx, device);

    if (argc > 2) {
        ctx.pixfmt = parse_pixel_format(argv[2]);
    }
    if (argc > 3) {
        ctx.frame_count = (uint32_t)atoi(argv[3]);
    }

    if (!run_capture(&ctx)) {
        cleanup_capture(&ctx);
        return EXIT_FAILURE;
    }

    cleanup_capture(&ctx);
    return EXIT_SUCCESS;
}
