import os
import sys
import time
import statistics

code_dir = os.path.dirname(os.path.realpath(__file__))
sys.path.append(f'{code_dir}/../')
from omegaconf import OmegaConf
from core.utils.utils import InputPadder
import argparse
import torch
import logging
import yaml
import imageio
import numpy as np
from Utils import (
    set_logging_format, set_seed, vis_disparity,
    depth2xyzmap, toOpen3dCloud, o3d,
)
from core.foundation_stereo import TrtRunner
import cv2


def resolve_onnx_cfg_path(onnx_dir: str) -> str:
    onnx_dir = os.path.normpath(onnx_dir)
    candidates = [
        os.path.join(onnx_dir, 'onnx.yaml'),
        os.path.join(os.path.dirname(onnx_dir), 'onnx.yaml'),
    ]
    for p in candidates:
        if os.path.exists(p):
            return p
    raise FileNotFoundError(
        f"onnx.yaml not found. Looked in: {candidates}. "
        "Please run scripts/make_onnx.py first to generate ONNX metadata."
    )


def prepare_image_pair(left_path: str, right_path: str, target_size: tuple, out_dir: str):
    """加载并预处理左右图像，返回 (img0_tensor, img1_tensor, img0_ori, img1_ori, fx, fy, H, W)"""
    img0 = imageio.imread(left_path)
    img1 = imageio.imread(right_path)
    if len(img0.shape) == 2:
        img0 = np.tile(img0[..., None], (1, 1, 3))
        img1 = np.tile(img1[..., None], (1, 1, 3))
    img0 = img0[..., :3]
    img1 = img1[..., :3]

    fx = target_size[1] / img0.shape[1]
    fy = target_size[0] / img0.shape[0]
    if fx != 1 or fy != 1:
        logging.warning(
            f">>>>>>>>>>>>>>>WARNING: resizing image to {target_size}, fx: {fx}, fy: {fy}, "
            "this is not recommended. It's best to make tensorrt engine with the same image size as the input image."
        )
    img0 = cv2.resize(img0, fx=fx, fy=fy, dsize=None)
    img1 = cv2.resize(img1, fx=fx, fy=fy, dsize=None)
    H, W = img0.shape[:2]
    img0_ori = img0.copy()
    img1_ori = img1.copy()

    imageio.imwrite(f'{out_dir}/left.png', img0)
    imageio.imwrite(f'{out_dir}/right.png', img1)

    img0_t = torch.as_tensor(img0).cuda().float()[None].permute(0, 3, 1, 2)
    img1_t = torch.as_tensor(img1).cuda().float()[None].permute(0, 3, 1, 2)
    return img0_t, img1_t, img0_ori, img1_ori, fx, fy, H, W


def run_inference(model, img0, img1):
    """执行一次完整推理并返回视差图张量"""
    return model.forward(img0, img1)


def benchmark(model, img0, img1, warmup_iters: int = 10, benchmark_iters: int = 100):
    """
    在模型已加载部署完成的前提下，对纯推理过程进行精确计时。
    使用 CUDA Event 测量 GPU 实际执行时间，排除数据加载和 Host 同步开销。
    """
    logging.info(f"[Benchmark] Warm-up {warmup_iters} iterations...")
    for i in range(warmup_iters):
        _ = run_inference(model, img0, img1)
    torch.cuda.synchronize()
    logging.info("[Benchmark] Warm-up done. Start benchmarking...")

    times_ms = []
    for i in range(benchmark_iters):
        start_event = torch.cuda.Event(enable_timing=True)
        end_event = torch.cuda.Event(enable_timing=True)

        start_event.record()
        _ = run_inference(model, img0, img1)
        end_event.record()

        torch.cuda.synchronize()
        elapsed_ms = start_event.elapsed_time(end_event)
        times_ms.append(elapsed_ms)

    # 统计
    mean_ms = statistics.mean(times_ms)
    median_ms = statistics.median(times_ms)
    min_ms = min(times_ms)
    max_ms = max(times_ms)
    std_ms = statistics.stdev(times_ms) if len(times_ms) > 1 else 0.0
    p90 = np.percentile(times_ms, 90)
    p95 = np.percentile(times_ms, 95)
    p99 = np.percentile(times_ms, 99)

    logging.info("=" * 60)
    logging.info(f"[Benchmark Results] Total iters: {benchmark_iters}")
    logging.info(f"  Mean:   {mean_ms:.3f} ms")
    logging.info(f"  Median: {median_ms:.3f} ms")
    logging.info(f"  Min:    {min_ms:.3f} ms")
    logging.info(f"  Max:    {max_ms:.3f} ms")
    logging.info(f"  Std:    {std_ms:.3f} ms")
    logging.info(f"  P90:    {p90:.3f} ms")
    logging.info(f"  P95:    {p95:.3f} ms")
    logging.info(f"  P99:    {p99:.3f} ms")
    logging.info(f"  FPS:    {1000.0 / mean_ms:.2f}")
    logging.info("=" * 60)

    return times_ms


def save_visualizations(disp, img0_ori, img1_ori, fx, args):
    """保存视差图可视化、深度图、点云等结果"""
    H, W = disp.shape
    cmap = None
    min_val = None
    max_val = None
    vis = vis_disparity(disp, min_val=min_val, max_val=max_val, cmap=cmap, color_map=cv2.COLORMAP_TURBO)
    vis = np.concatenate([img0_ori, img1_ori, vis], axis=1)
    imageio.imwrite(f'{args.out_dir}/disp_vis.png', vis)
    s = 1280 / vis.shape[1]
    resized_vis = cv2.resize(vis, (int(vis.shape[1] * s), int(vis.shape[0] * s)))
    cv2.imshow('disp', resized_vis[:, :, ::-1])
    cv2.waitKey(0)

    if args.remove_invisible:
        yy, xx = np.meshgrid(np.arange(disp.shape[0]), np.arange(disp.shape[1]), indexing='ij')
        us_right = xx - disp
        invalid = us_right < 0
        disp[invalid] = np.inf

    if args.get_pc:
        with open(args.intrinsic_file, 'r') as f:
            lines = f.readlines()
            K = np.array(list(map(float, lines[0].rstrip().split()))).astype(np.float32).reshape(3, 3)
            baseline = float(lines[1])
        K[:2] *= np.array([fx, fy], dtype=np.float32)[:, np.newaxis]
        depth = K[0, 0] * baseline / disp
        np.save(f'{args.out_dir}/depth_meter.npy', depth)
        xyz_map = depth2xyzmap(depth, K)
        pcd = toOpen3dCloud(xyz_map.reshape(-1, 3), img0_ori.reshape(-1, 3))
        keep_mask = (np.asarray(pcd.points)[:, 2] > 0) & (np.asarray(pcd.points)[:, 2] <= args.zfar)
        keep_ids = np.arange(len(np.asarray(pcd.points)))[keep_mask]
        pcd = pcd.select_by_index(keep_ids)
        o3d.io.write_point_cloud(f'{args.out_dir}/cloud.ply', pcd)
        logging.info(f"PCL saved to {args.out_dir}")

        if args.denoise_cloud:
            logging.info("[Optional step] denoise point cloud...")
            cl, ind = pcd.remove_radius_outlier(nb_points=args.denoise_nb_points, radius=args.denoise_radius)
            inlier_cloud = pcd.select_by_index(ind)
            o3d.io.write_point_cloud(f'{args.out_dir}/cloud_denoise.ply', inlier_cloud)
            pcd = inlier_cloud

        logging.info("Visualizing point cloud. Press ESC to exit.")
        vis = o3d.visualization.Visualizer()
        vis.create_window()
        vis.add_geometry(pcd)
        vis.get_render_option().point_size = 1.0
        vis.get_render_option().background_color = np.array([0.5, 0.5, 0.5])
        ctr = vis.get_view_control()
        ctr.set_front([0, 0, -1])
        id = np.asarray(pcd.points)[:, 2].argmin()
        ctr.set_lookat(np.asarray(pcd.points)[id])
        ctr.set_up([0, -1, 0])
        vis.run()
        vis.destroy_window()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--onnx_dir', default=f'{code_dir}/output', type=str)
    parser.add_argument('--left_file', default=f'{code_dir}/../assets/left.png', type=str)
    parser.add_argument('--right_file', default=f'{code_dir}/../assets/right.png', type=str)
    parser.add_argument('--intrinsic_file', default=f'{code_dir}/../assets/K.txt', type=str,
                        help='camera intrinsic matrix and baseline file')
    parser.add_argument('--out_dir', default='/home/bowen/debug/stereo_output', type=str)
    parser.add_argument('--remove_invisible', default=1, type=int)
    parser.add_argument('--denoise_cloud', default=1, type=int)
    parser.add_argument('--denoise_nb_points', type=int, default=30, help='number of points to consider for radius outlier removal')
    parser.add_argument('--denoise_radius', type=float, default=0.03, help='radius to use for outlier removal')
    parser.add_argument('--get_pc', type=int, default=1, help='save point cloud output')
    parser.add_argument('--zfar', type=float, default=100, help="max depth to include in point cloud")

    # Benchmark 相关参数
    parser.add_argument('--benchmark', type=int, default=0,
                        help='Enable benchmark mode. 1=only measure inference latency, 0=normal demo mode.')
    parser.add_argument('--benchmark_iters', type=int, default=100,
                        help='Number of inference iterations for benchmarking.')
    parser.add_argument('--warmup_iters', type=int, default=10,
                        help='Number of warm-up iterations before benchmarking.')

    args = parser.parse_args()

    set_logging_format()
    set_seed(0)
    torch.autograd.set_grad_enabled(False)
    os.makedirs(args.out_dir, exist_ok=True)

    onnx_cfg_path = resolve_onnx_cfg_path(args.onnx_dir)
    with open(onnx_cfg_path, 'r') as ff:
        cfg: dict = yaml.safe_load(ff)
    for k in args.__dict__:
        if args.__dict__[k] is not None:
            cfg[k] = args.__dict__[k]
    args = OmegaConf.create(cfg)
    logging.info(f"args:\n{args}")

    # ========== 模型加载与部署（不计入 benchmark 时间） ==========
    logging.info("Loading TensorRT engines...")
    model = TrtRunner(args, args.onnx_dir + '/feature_runner.engine', args.onnx_dir + '/post_runner.engine')
    logging.info("Engines loaded.")

    # ========== 数据准备 ==========
    img0, img1, img0_ori, img1_ori, fx, fy, H, W = prepare_image_pair(
        args.left_file, args.right_file, tuple(args.image_size), args.out_dir
    )
    logging.info(f"img0 tensor shape: {img0.shape}, img1 tensor shape: {img1.shape}")

    # ========== Benchmark 模式 ==========
    if args.benchmark:
        benchmark(model, img0, img1, warmup_iters=args.warmup_iters, benchmark_iters=args.benchmark_iters)
        return

    # ========== 普通 Demo 模式 ==========
    logging.info("Start forward, 1st time run can be slow due to compilation")
    disp = run_inference(model, img0, img1)
    logging.info("forward done")
    disp = disp.data.cpu().numpy().reshape(H, W).clip(0, None) * 1 / fx
    save_visualizations(disp, img0_ori, img1_ori, fx, args)


if __name__ == "__main__":
    main()
