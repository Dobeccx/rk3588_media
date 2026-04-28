# RK3588 MIPI Camera to V4L2 Sample

这个最小样例用于在 `RK3588` 上完成两件事：

1. 从 `MIPI CSI` 相机链路接入视频节点。
2. 通过 `V4L2` 采集图像流并保存到文件。

## 1. RK3588 上常见相机链路

`RK3588` 上的 MIPI 相机通常会经过下面这类媒体拓扑：

`sensor -> mipi csi2 dphy -> mipi csi2 host -> rkcif / rkisp -> /dev/videoX`

实际节点名字会因内核版本和 BSP 不同而变化，但排查思路一致：

- 先确认 sensor 驱动加载成功。
- 再确认 media graph 已经连通。
- 最后找到真正能抓图的 `/dev/videoX`。

## 2. 先确认设备节点

在板子上执行：

```bash
media-ctl -p -d /dev/media0
v4l2-ctl --list-devices
v4l2-ctl --list-formats-ext -d /dev/video0
```

如果是 Rockchip ISP 链路，常见可抓流节点可能是：

- `rkisp_mainpath`
- `rkisp_selfpath`
- `rkcif_mipi_lvds`

不同 BSP 上不一定是 `/dev/video0`，请以 `v4l2-ctl --list-devices` 输出为准。

## 3. 编译

```bash
mkdir -p build
cd build
cmake ..
make -j
```

生成程序：

```bash
./v4l2_capture
```

注意：

- 这个示例需要在 `Linux` 环境编译。
- 如果你现在是在 `Windows` 主机开发，请把代码同步到 `RK3588` 板子或交叉编译环境再构建。
- 当前仓库里的 `CMakeLists.txt` 已经限制为仅在 Linux 下编译，避免误用本机 Windows 编译器。

## 4. 运行

默认参数：

```bash
./v4l2_capture /dev/video0 capture.bin 1920 1080 NV12 100
```

参数说明：

```text
./v4l2_capture <device> <output> <width> <height> <pixfmt> <frame_count>
```

支持格式：

- `NV12`
- `YUYV`
- `MJPG`

例如：

```bash
./v4l2_capture /dev/video11 frame_nv12.yuv 1920 1080 NV12 60
./v4l2_capture /dev/video11 frame_yuyv.yuv 1280 720 YUYV 120
./v4l2_capture /dev/video11 frame.mjpg 1920 1080 MJPG 30
```

## 5. 预览采集结果

如果抓到的是 `NV12`：

```bash
ffplay -f rawvideo -pixel_format nv12 -video_size 1920x1080 capture.bin
```

如果抓到的是 `YUYV`：

```bash
ffplay -f rawvideo -pixel_format yuyv422 -video_size 1280x720 capture.bin
```

如果抓到的是 `MJPG`，可以直接用播放器打开，或者进一步解码。

## 6. RK3588 上经常遇到的问题

### `VIDIOC_S_FMT` 失败

原因通常是：

- 当前 `/dev/videoX` 不是最终 capture 节点。
- 上游 `sensor` / `csi` / `isp` pad format 没有配好。
- 申请的分辨率或像素格式不被 sensor 支持。

建议先用：

```bash
media-ctl -p -d /dev/media0
v4l2-ctl -d /dev/videoX --all
v4l2-ctl -d /dev/videoX --list-formats-ext
```

### `select timeout`

通常表示视频流没有真正跑起来，重点检查：

- MIPI sensor 有没有出时钟和数据。
- dmesg 里是否有 `csi`, `dphy`, `rkcif`, `rkisp` 报错。
- 是否需要先通过 `media-ctl` 配 pad format 再开流。

### 采到的数据花屏

重点核对：

- sensor 输出格式和 V4L2 设置格式是否一致。
- 是不是把 `RAW Bayer` 节点误当成 `YUV` 节点在抓。
- stride / bytesperline 是否被驱动自动调整。

## 7. 下一步怎么扩展

这个样例现在只是把流保存到文件。后续可以继续扩展为：

- 对接 `MPP` 做 `H.264/H.265` 编码。
- 对接 `RGA` 做缩放、颜色转换。
- 直接推 `RTSP/RTMP/WebRTC`。
- 接入你自己的 AI 处理链。

## 8. 说明

这个示例假设：

- 内核和设备树已经把 `RK3588 + MIPI sensor` 基本点亮。
- 系统里已有 `V4L2` 设备节点。
- 用户态只负责从 `/dev/videoX` 拉流。

如果你下一步要的是“从设备树到驱动到用户态整条链路都搭起来”，我可以继续直接帮你补一版：

1. `RK3588 MIPI 相机 bring-up` 清单  
2. `media-ctl + v4l2-ctl` 调试脚本  
3. 接 `Rockchip MPP` 编码输出的完整 demo
