#include "capture.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

static int xioctl(int fd, unsigned long request, void *arg)
{
    int ret;
    do {
        ret = ioctl(fd, request, arg);
    } while (ret == -1 && errno == EINTR);
    return ret;
}

void init_capture_context(struct capture_context *ctx, const char *device)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->device = device;
    ctx->width = DEFAULT_WIDTH;
    ctx->height = DEFAULT_HEIGHT;
    ctx->pixfmt = V4L2_PIX_FMT_NV12;
    ctx->frame_count = DEFAULT_FRAME_COUNT;
    ctx->timeout_sec = DEFAULT_TIMEOUT_SEC;
    ctx->fd = -1;
}

static bool open_device(struct capture_context *ctx)
{
    ctx->fd = open(ctx->device, O_RDWR | O_NONBLOCK, 0);
    if (ctx->fd < 0) {
        perror("open video device");
        return false;
    }
    return true;
}

static bool query_capability(struct capture_context *ctx)
{
    struct v4l2_capability cap;
    memset(&cap, 0, sizeof(cap));

    if (xioctl(ctx->fd, VIDIOC_QUERYCAP, &cap) < 0) {
        perror("VIDIOC_QUERYCAP");
        return false;
    }

    if (!(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE) &&
        !(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE_MPLANE)) {
        fprintf(stderr, "%s is not a capture device\n", ctx->device);
        return false;
    }

    if (!(cap.capabilities & V4L2_CAP_STREAMING)) {
        fprintf(stderr, "%s does not support streaming I/O\n", ctx->device);
        return false;
    }

    if (cap.capabilities & V4L2_CAP_VIDEO_CAPTURE_MPLANE) {
        fprintf(stderr, "multi-plane capture is not handled in this sample yet\n");
        return false;
    }

    ctx->buf_type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    return true;
}

static bool set_format(struct capture_context *ctx)
{
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));

    fmt.type = ctx->buf_type;
    fmt.fmt.pix.width = ctx->width;
    fmt.fmt.pix.height = ctx->height;
    fmt.fmt.pix.pixelformat = ctx->pixfmt;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;

    if (xioctl(ctx->fd, VIDIOC_S_FMT, &fmt) < 0) {
        perror("VIDIOC_S_FMT");
        return false;
    }

    ctx->width = fmt.fmt.pix.width;
    ctx->height = fmt.fmt.pix.height;
    ctx->pixfmt = fmt.fmt.pix.pixelformat;
    return true;
}

static bool request_and_map_buffers(struct capture_context *ctx)
{
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));

    req.count = BUFFER_COUNT;
    req.type = ctx->buf_type;
    req.memory = V4L2_MEMORY_MMAP;

    if (xioctl(ctx->fd, VIDIOC_REQBUFS, &req) < 0) {
        perror("VIDIOC_REQBUFS");
        return false;
    }

    if (req.count < 2) {
        fprintf(stderr, "insufficient buffer memory\n");
        return false;
    }

    ctx->buffers = calloc(req.count, sizeof(*ctx->buffers));
    if (!ctx->buffers) {
        perror("calloc buffers");
        return false;
    }

    ctx->buffer_count = req.count;
    for (uint32_t i = 0; i < ctx->buffer_count; ++i) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));

        buf.type = ctx->buf_type;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;

        if (xioctl(ctx->fd, VIDIOC_QUERYBUF, &buf) < 0) {
            perror("VIDIOC_QUERYBUF");
            return false;
        }

        ctx->buffers[i].length = buf.length;
        ctx->buffers[i].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE,
                                     MAP_SHARED, ctx->fd, buf.m.offset);
        if (ctx->buffers[i].start == MAP_FAILED) {
            perror("mmap");
            ctx->buffers[i].start = NULL;
            return false;
        }
    }

    return true;
}

static bool queue_all_buffers(struct capture_context *ctx)
{
    for (uint32_t i = 0; i < ctx->buffer_count; ++i) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));

        buf.type = ctx->buf_type;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;

        if (xioctl(ctx->fd, VIDIOC_QBUF, &buf) < 0) {
            perror("VIDIOC_QBUF");
            return false;
        }
    }

    return true;
}

static bool start_stream(struct capture_context *ctx)
{
    if (xioctl(ctx->fd, VIDIOC_STREAMON, &ctx->buf_type) < 0) {
        perror("VIDIOC_STREAMON");
        return false;
    }
    return true;
}

static void stop_stream(struct capture_context *ctx)
{
    if (ctx->fd >= 0) {
        xioctl(ctx->fd, VIDIOC_STREAMOFF, &ctx->buf_type);
    }
}

static int wait_for_frame(struct capture_context *ctx)
{
    fd_set fds;
    struct timeval tv;

    FD_ZERO(&fds);
    FD_SET(ctx->fd, &fds);

    tv.tv_sec = ctx->timeout_sec;
    tv.tv_usec = 0;

    return select(ctx->fd + 1, &fds, NULL, NULL, &tv);
}

static void handle_captured_frame(const struct capture_context *ctx,
                                  const struct v4l2_buffer *buf,
                                  const void *data)
{
    (void)data;

    printf("frame=%u bytes=%u sequence=%u timestamp=%ld.%06ld %ux%u %s\n",
           buf->sequence, buf->bytesused, buf->sequence,
           (long)buf->timestamp.tv_sec, (long)buf->timestamp.tv_usec,
           ctx->width, ctx->height, pixel_format_name(ctx->pixfmt));

    /* TODO: process the captured frame here, such as MPP encode or AI inference. */
}

static bool capture_frames(struct capture_context *ctx)
{
    for (uint32_t frame = 0; frame < ctx->frame_count; ++frame) {
        int ready = wait_for_frame(ctx);
        if (ready < 0) {
            perror("select");
            return false;
        }
        if (ready == 0) {
            fprintf(stderr, "select timeout\n");
            return false;
        }

        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = ctx->buf_type;
        buf.memory = V4L2_MEMORY_MMAP;

        if (xioctl(ctx->fd, VIDIOC_DQBUF, &buf) < 0) {
            if (errno == EAGAIN) {
                --frame;
                continue;
            }
            perror("VIDIOC_DQBUF");
            return false;
        }

        handle_captured_frame(ctx, &buf, ctx->buffers[buf.index].start);

        if (xioctl(ctx->fd, VIDIOC_QBUF, &buf) < 0) {
            perror("VIDIOC_QBUF");
            return false;
        }
    }

    return true;
}

bool run_capture(struct capture_context *ctx)
{
    bool stream_started = false;
    bool ok = false;

    if (!open_device(ctx)) {
        goto done;
    }
    if (!query_capability(ctx)) {
        goto done;
    }
    if (!set_format(ctx)) {
        goto done;
    }
    if (!request_and_map_buffers(ctx)) {
        goto done;
    }
    if (!queue_all_buffers(ctx)) {
        goto done;
    }
    if (!start_stream(ctx)) {
        goto done;
    }

    stream_started = true;
    printf("capture start: dev=%s %ux%u %s frames=%u\n",
           ctx->device, ctx->width, ctx->height,
           pixel_format_name(ctx->pixfmt), ctx->frame_count);

    ok = capture_frames(ctx);

done:
    if (stream_started) {
        stop_stream(ctx);
    }
    return ok;
}

void cleanup_capture(struct capture_context *ctx)
{
    if (ctx->buffers) {
        for (uint32_t i = 0; i < ctx->buffer_count; ++i) {
            if (ctx->buffers[i].start) {
                munmap(ctx->buffers[i].start, ctx->buffers[i].length);
            }
        }
        free(ctx->buffers);
        ctx->buffers = NULL;
    }

    if (ctx->fd >= 0) {
        close(ctx->fd);
        ctx->fd = -1;
    }
}
