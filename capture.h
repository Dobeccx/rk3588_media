#ifndef CAPTURE_H
#define CAPTURE_H

#include <linux/videodev2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BUFFER_COUNT 4
#define DEFAULT_WIDTH 3840
#define DEFAULT_HEIGHT 2160
#define DEFAULT_FRAME_COUNT 100
#define DEFAULT_TIMEOUT_SEC 2

struct buffer {
    void *start;
    size_t length;
};

struct capture_context {
    const char *device;
    uint32_t width;
    uint32_t height;
    uint32_t pixfmt;
    uint32_t frame_count;
    int timeout_sec;
    int fd;
    enum v4l2_buf_type buf_type;
    struct buffer *buffers;
    uint32_t buffer_count;
};

uint32_t parse_pixel_format(const char *fmt);
const char *pixel_format_name(uint32_t pixfmt);
void build_device_path(const char *arg, char *device, size_t size);
void print_usage(const char *program);
void init_capture_context(struct capture_context *ctx, const char *device);
bool run_capture(struct capture_context *ctx);
void cleanup_capture(struct capture_context *ctx);

#endif
