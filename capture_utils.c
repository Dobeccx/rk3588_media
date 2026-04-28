#include "capture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t parse_pixel_format(const char *fmt)
{
    if (strcmp(fmt, "NV12") == 0) {
        return V4L2_PIX_FMT_NV12;
    }
    if (strcmp(fmt, "YUYV") == 0) {
        return V4L2_PIX_FMT_YUYV;
    }
    if (strcmp(fmt, "MJPG") == 0) {
        return V4L2_PIX_FMT_MJPEG;
    }

    fprintf(stderr, "unsupported pixel format: %s\n", fmt);
    fprintf(stderr, "supported formats: NV12, YUYV, MJPG\n");
    exit(EXIT_FAILURE);
}

const char *pixel_format_name(uint32_t pixfmt)
{
    switch (pixfmt) {
    case V4L2_PIX_FMT_NV12:
        return "NV12";
    case V4L2_PIX_FMT_YUYV:
        return "YUYV";
    case V4L2_PIX_FMT_MJPEG:
        return "MJPG";
    default:
        return "UNKNOWN";
    }
}

void build_device_path(const char *arg, char *device, size_t size)
{
    if (strncmp(arg, "/dev/", 5) == 0) {
        snprintf(device, size, "%s", arg);
        return;
    }

    snprintf(device, size, "/dev/%s", arg);
}

void print_usage(const char *program)
{
    fprintf(stderr, "usage: %s <video-node> [pixfmt] [frame_count]\n", program);
    fprintf(stderr, "example: %s video0\n", program);
    fprintf(stderr, "example: %s /dev/video11 NV12 300\n", program);
}
